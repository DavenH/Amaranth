#!/usr/bin/env python3
"""Validate and apply repository-held patches for the pinned JUCE 8.0.4 SDK."""
import argparse
import hashlib
import json
import os
from pathlib import Path, PurePosixPath
import re
import stat
import subprocess
import sys

HEAD = '51d11a2be6d5c97ccf12b4e5e827006e19f0555a'
TAG = '8.0.4'
REPOSITORY = Path(__file__).resolve().parents[1]


def git(root, *arguments):
    result = subprocess.run(['git', '-C', str(root), *arguments], capture_output=True, check=False)
    if result.returncode:
        raise RuntimeError(result.stderr.decode(errors='replace').strip() or 'git command failed')
    return result.stdout.decode(errors='surrogateescape')


def is_relative_to(path, root):
    try:
        path.relative_to(root)
        return True
    except ValueError:
        return False


def checked_path(root, name):
    relative = PurePosixPath(name)
    if (relative.is_absolute() or not relative.parts or relative.as_posix() != name
            or any(part in ('.', '..', '.git') for part in relative.parts)):
        raise ValueError('Unsafe relative path: ' + name)
    path = root
    for index, part in enumerate(relative.parts):
        path = path / part
        if path.is_symlink():
            raise ValueError('Symlink is not permitted: ' + str(path))
        if path.exists() and index < len(relative.parts) - 1 and not path.is_dir():
            raise ValueError('Non-directory parent: ' + str(path))
    if not is_relative_to(path.resolve(), root):
        raise ValueError('Path escapes owner: ' + name)
    return path


def digest(path):
    if not path.exists():
        return None
    if not stat.S_ISREG(path.lstat().st_mode):
        raise ValueError('Expected a regular file: ' + str(path))
    return hashlib.sha256(path.read_bytes()).hexdigest()


def main(manifest_relative, description):
    parser = argparse.ArgumentParser(description=description)
    parser.add_argument('--sdk-root', required=True)
    modes = parser.add_mutually_exclusive_group()
    modes.add_argument('--check', action='store_true', help='Read-only check (default)')
    modes.add_argument('--apply', action='store_true')
    modes.add_argument('--revert', action='store_true')
    args = parser.parse_args()
    supplied = Path(args.sdk_root).expanduser().absolute()
    root = supplied.resolve()
    if root != supplied or not root.is_dir():
        raise ValueError('--sdk-root must be a real directory without symlink/path aliases')
    if Path(git(root, 'rev-parse', '--show-toplevel').strip()).resolve() != root:
        raise ValueError('--sdk-root must name the SDK Git worktree root')
    manifest_path = checked_path(REPOSITORY, manifest_relative)
    manifest_hash = digest(manifest_path)
    if manifest_hash is None:
        raise ValueError('Repository-held manifest is missing')
    manifest = json.loads(manifest_path.read_text())
    if (manifest['apiVersion'], manifest['sdkHead'], manifest['sdkTag']) != (1, HEAD, TAG):
        raise ValueError('Manifest does not describe the pinned JUCE/API version')
    patch = checked_path(manifest_path.parent, manifest['patch'])
    if digest(patch) != manifest['patchSha256']:
        raise ValueError('Repository-held patch hash mismatch')
    files = manifest['files']
    if not isinstance(files, dict) or not files:
        raise ValueError('Manifest needs target files')
    for name, facts in files.items():
        required = {'beforeSha256', 'afterSha256'}
        allowed = required | {'beforeLines', 'afterLines', 'lineEnding'}
        if not name.startswith('modules/') or not required <= set(facts) or not set(facts) <= allowed:
            raise ValueError('Unexpected target/manifest fields: ' + name)
        if any(type(facts[key]) is not int or facts[key] < 0 for key in ('beforeLines', 'afterLines') if key in facts):
            raise ValueError('Invalid line-count metadata: ' + name)
        if 'lineEnding' in facts and facts['lineEnding'] != 'CRLF':
            raise ValueError('Unexpected SDK line-ending metadata: ' + name)
        for key in ('beforeSha256', 'afterSha256'):
            value = facts[key]
            if value is None and key == 'beforeSha256':
                continue
            if not isinstance(value, str) or not re.fullmatch('[0-9a-f]{64}', value):
                raise ValueError('Invalid target hash: ' + name)
        checked_path(root, name)
    # The hashed patch may touch only the independently classified target files.
    headers = []
    lines = patch.read_text().splitlines()
    for index, line in enumerate(lines):
        if line.startswith(('rename from ', 'rename to ', 'copy from ', 'copy to ', 'GIT binary patch', 'Binary files ')):
            raise ValueError('Rename/copy/binary patch operations are not permitted')
        if line.startswith('diff --git '):
            names = line[len('diff --git '):].split(' ')
            if len(names) != 2 or not names[0].startswith('a/') or names[1] != 'b/' + names[0][2:] or names[0][2:] not in files:
                raise ValueError('Unexpected Git patch owner')
        if 'mode ' in line and re.search(r'\b(?:120000|160000)\b', line):
            raise ValueError('Symlink/submodule patch modes are not permitted')
        if line.startswith('--- '):
            old = line[4:]
            new = lines[index + 1][4:] if index + 1 < len(lines) and lines[index + 1].startswith('+++ ') else ''
            if not new.startswith('b/') or new[2:] not in files or new[2:] in headers:
                raise ValueError('Unexpected/duplicate patch target header')
            name = new[2:]
            expected_old = '/dev/null' if files[name]['beforeSha256'] is None else 'a/' + name
            if old != expected_old:
                raise ValueError('Unexpected old patch owner: ' + name)
            headers.append(name)
    if set(headers) != set(files):
        raise ValueError('Patch target headers differ from manifest')

    def snapshot():
        if git(root, 'rev-parse', 'HEAD').strip() != HEAD:
            raise ValueError('SDK HEAD differs from pinned JUCE commit')
        if git(root, 'rev-parse', '--verify', 'refs/tags/' + TAG + '^{commit}').strip() != HEAD:
            raise ValueError('SDK tag differs from pinned JUCE commit')
        if digest(manifest_path) != manifest_hash or digest(patch) != manifest['patchSha256']:
            raise ValueError('Repository manifest/patch changed during operation')
        return {name: digest(checked_path(root, name)) for name in files}

    before = snapshot()
    pre = {name: facts['beforeSha256'] for name, facts in files.items()}
    post = {name: facts['afterSha256'] for name, facts in files.items()}
    state = 'pre' if before == pre else 'post' if before == post else None
    if state is None:
        raise ValueError('SDK target files are partial or mismatched; refusing any mutation')
    changed = git(root, 'diff', '--no-renames', '--name-only', '-z', 'HEAD', '--').split('\0')
    untracked = git(root, 'ls-files', '--others', '--exclude-standard', '-z').split('\0')
    unrelated = sorted((set(changed) | set(untracked)) - set(files) - {''})
    def dirty_snapshot():
        result = {}
        for name in unrelated:
            path = root / name
            if path.is_symlink():
                result[name] = ['symlink', str(os.readlink(path))]
            elif not is_relative_to(path.resolve(), root):
                result[name] = ['outside-worktree-alias', str(path.resolve())]
            else:
                result[name] = [stat.S_IMODE(path.lstat().st_mode) if path.exists() else None, digest(path)]
        return result
    dirty_before = dirty_snapshot()
    reverse = ['-R'] if state == 'post' else []
    git(root, 'apply', '--check', *reverse, '--', str(patch))
    if snapshot() != before:
        raise ValueError('SDK target files changed during check')
    desired = 'post' if args.apply else 'pre' if args.revert else state
    action = 'check'
    if (args.apply or args.revert) and desired != state:
        git(root, 'apply', *reverse, '--', str(patch))
        action = 'revert' if args.revert else 'apply'
    elif args.apply or args.revert:
        action = 'already-applied' if args.apply else 'already-reverted'
    if snapshot() != (post if desired == 'post' else pre):
        raise RuntimeError('Post-operation target verification failed; inspect SDK without automatic cleanup')
    if dirty_snapshot() != dirty_before:
        raise RuntimeError('Unrelated dirty paths changed during operation; no automatic cleanup attempted')
    print(json.dumps({'action': action, 'state': desired, 'sdkRoot': str(root), 'sdkHead': HEAD,
                      'sdkTag': TAG, 'unrelatedDirtyPathsPreserved': unrelated,
                      'unrelatedDirtyFingerprints': dirty_before,
                      'targetHashes': snapshot()}, indent=2))


def run(manifest_relative, description):
    try:
        main(manifest_relative, description)
    except (OSError, RuntimeError, ValueError, KeyError, TypeError) as error:
        print(json.dumps({'error': str(error)}), file=sys.stderr)
        sys.exit(1)
