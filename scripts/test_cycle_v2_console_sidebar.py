#!/usr/bin/env python3
"""Check canvas menus, the curve strip, footer help, and native canvas captures."""
import argparse
import json
import os
from pathlib import Path
import subprocess
import sys
import time

from cycle_automation_support.session import Session

ROOT = Path(__file__).resolve().parent.parent


def check():
    from cycle_automation_support.registry import registry
    from test_cycle_v2_native_edit_smoke import CLICK, NativeEditSmoke
    output = ROOT / '.context/tmp/console-sidebar'
    output.mkdir(parents=True, exist_ok=True)
    native = NativeEditSmoke()
    native.app_pid = int(os.environ['CYCLE_APP_PID'])
    with registry() as records:
        native.record = next(r for r in records['instances'].values()
                if r['pid'] == native.app_pid and r['socket'] == os.environ['CYCLE_AGENT_SESSION'])
    os.environ['CYCLE_V2_NATIVE_CAPTURE_DIR'] = str(output)
    with Session(os.environ['CYCLE_AGENT_SESSION'], timeout=120) as session:
        def send(**payload):
            result = session.command(payload)
            assert result.get('ok') and result['result'].get('ok'), result
            return result['result'].get('data', {})

        def targets():
            return {t['id']: t for t in send(command='inspectPointerTargets')['targets']}

        opened = send(command='openGraph', path=str(ROOT / 'cycle-v2/content/presets/sitar-pad.cyclegraph'))
        assert opened['guideCount'] > 0
        send(command='resizeWindow', width=1728, height=994)
        native.focus_app()
        observed = targets()
        ids = ['palette:' + category for category in ('Context', 'Transform', 'Math', 'Source', 'Control', 'FX')]
        ids += ['guide:guide1', 'guideShelf.add']
        tools = [observed[name]['bounds'] for name in ids]
        assert all(a['x'] + a['width'] <= b['x'] + .01 for a, b in zip(tools, tools[1:])), tools
        assert len({b['y'] + b['height'] / 2 for b in tools}) == 1, tools
        origin = observed['comparisonWorkspace']['screenBounds']
        info = observed['workspace.presetInformation']['bounds']
        tray = observed['comparison.drop']['bounds']
        assert tray['y'] == info['y'] == origin['height'] - 29, (origin, tray, info)
        assert tray['x'] + tray['width'] == observed['canvas']['bounds']['width'] - 18, (origin, tray)
        evidence = {'tools': tools, 'informationButton': info, 'tray': tray}
        native.capture('tools', origin)

        def centre(identifier):
            b = observed[identifier]['bounds']
            x = round(origin['x'] + b['x'] + b['width'] / 2)
            y = round(origin['y'] + b['y'] + b['height'] / 2)
            return f'{x},{y}'

        def choose(identifier, *keys):
            native.click('c:' + centre(identifier), 'w:250', *('kp:' + key for key in keys))

        def state():
            return send(command='snapshotState')

        before = state()['nodeCount']
        choose('palette:Context')
        send(command='resetCanvasPerformance')
        # Keep the popup focused while traversing the bar in both directions.
        sweep = ['Transform', 'Math', 'Source', 'Control', 'FX', 'Control', 'Source', 'Math']
        moves = ['m:' + centre('palette:' + category) for category in sweep]
        moves.append('m:' + centre('edge:0'))
        subprocess.run([CLICK, '-w', '120', *moves], check=True)
        time.sleep(.2)
        assert state()['hoveredEdgeIndex'] == -1
        metrics = send(command='inspectCanvasPerformance')
        evidence['menuSweep'] = metrics
        assert metrics['repaintScopes']['canvas'] == 0, metrics['repaintScopes']
        for stage in ('nodes', 'cables'):
            assert metrics['presentationStages'][stage]['count'] == 0, stage
        # Select the second row in the Math popup without clicking another heading.
        math = observed['palette:Math']['bounds']
        x = round(origin['x'] + math['x'] + math['width'] / 2)
        y = round(origin['y'] + math['y'] + math['height'] + 34)
        subprocess.run([CLICK, 'm:' + centre('palette:Math'), 'w:150',
                        f'm:{x},{y}', 'w:120', f'c:{x},{y}'], check=True)
        time.sleep(.3)
        native.click(f"m:{round(origin['x'] + 120)},{round(origin['y'] + 240)}")
        placement = state()['consoleText']
        assert 'Multiply' in placement, placement
        native.press_native_key('escape')
        time.sleep(.15)
        assert 'Click to place' not in state()['consoleText']
        assert state()['nodeCount'] == before
        choose('palette:Math', 'arrow-down', 'return')
        native.click(f"c:{round(origin['x'] + 120)},{round(origin['y'] + 240)}")
        placed = state()
        assert placed['nodeCount'] == before + 1 and placed['nodes'][-1]['kind'] == 'Add'
        send(command='undo')
        assert state()['nodeCount'] == before
        choose('preset.name', 'arrow-down', 'return')
        send(command='key', area='modal', key='escape')
        time.sleep(.3)
        assert [targets()[name]['bounds'] for name in ids] == tools
        mod = targets()['PerformanceKeyboard.ModWheel']['bounds']
        point = (round(origin['x'] + mod['x'] + mod['width']/2),
                round(origin['y'] + mod['y'] + mod['height']/2))
        native.click(f'm:{point[0]},{point[1]}')
        time.sleep(.3)
        current = send(command='snapshotState')
        assert 'MOD' in current['consoleText'], current['consoleText']
        assert not any(c in current['consoleText'] for c in '\r\n\t')
        evidence['hoverState'] = current
        native.capture('console-hover', origin)
        wide_zoom = send(command='snapshotState')['zoom']
        send(command='resizeWindow', width=800, height=700)
        assert send(command='snapshotState')['zoom'] < wide_zoom
        time.sleep(.2)
        native.capture('compact', targets()['comparisonWorkspace']['screenBounds'])
        send(command='resizeWindow', width=1728, height=994)
        (output / 'results.json').write_text(json.dumps(evidence, indent=2) + '\n')
        print(json.dumps({'ok': True, 'artifacts': str(output)}))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--no-build', action='store_true')
    parser.add_argument('--in-session', action='store_true')
    args = parser.parse_args()
    if args.in_session:
        check()
        return 0
    command = [sys.executable, str(ROOT / 'scripts/cycle_automation.py'), 'exec',
            '--product', 'cycle-v2', '--clean', '--foreground']
    if args.no_build:
        command.append('--no-build')
    return subprocess.run(command + ['--', sys.executable, str(Path(__file__).resolve()),
            '--in-session'], cwd=ROOT).returncode


if __name__ == '__main__':
    sys.exit(main())
