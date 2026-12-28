# Cycle V2 Canvas Scene Geometry And Cables

## Status

Complete (2026-07-17).

`NodeCanvasSceneSnapshot` now owns the visible and hit-test cable paths,
endpoints, and endpoint kind. JUCE/OpenGL rendering, automation bounds, edge
selection, and splice targeting consume that shared product. Cable painting is
isolated in `NodeCableRenderer`; `NodeCanvas` no longer constructs cable paths
or resolves attachment endpoints.

Verified by the full Cycle V2 suite (3,298 assertions in 283 cases), the
standalone build, focused cable/scene contracts, and an OS-captured canvas with
ordinary and attachment cables plus an expanded OpenGL editor.

## Problem

`NodeCanvas` still rebuilds port locations, attachment endpoints, cable paths,
edge hit geometry, and cable painting independently of `NodeCanvasScene`.
Rendering, hit testing, automation inspection, and splice targeting can
therefore disagree, while the component retains several hundred lines of
non-coordination code.

## Design

- Make `NodeCanvasSceneSnapshot` the authoritative screen-space product for
  ports and cables, including the visible cable path and endpoint kind.
- Add a stateless `NodeCableRenderer` that paints a scene edge from an explicit
  style value and paints an in-progress connection from explicit geometry.
- Have hit testing, splice targeting, JUCE cable painting, and OpenGL cable
  submission consume the same scene edge.
- Keep graph validation/domain resolution, gesture state, and graph mutation
  in their existing owners. Do not introduce callbacks or a node-kind registry.

## Acceptance

- Standard and dynamic-attachment edges share one path/endpoints across
  rendering and hit testing.
- Splice targeting uses cached scene hit paths and preserves graph-validity
  filtering.
- Cable rendering tests cover ordinary, attachment, invalid, selected, and
  splice-target styles without exact-pixel assertions.
- Cycle V2 tests and standalone build pass; `NodeCanvas` no longer implements
  cable path construction or endpoint resolution.

## Trimesh sockets

Centre the output on its selected edge regardless of the bottom context
input. The scene retains the unconnected Trimesh context socket for compatible
cable drops only. Use the indexed incoming edge to reveal it for painting,
ordinary hits and automation until disconnected. Inherited voice context
does not count. Keep the graph, routing and saved positions unchanged.

The scene owns socket geometry and visibility. Presentation consumes that
decision in its existing socket pass, and the automation inspector filters
the retained targets. Both large consumers stay focused on rendering and
target export respectively. Verify connection, removal, snap and rotated
output placement in the scene and inspect Buddha in the standalone app.

Verified with the standalone Buddha capture and 12 focused CTest cases.
The quick-create badge fixture now enables morph axes explicitly because a
new static mesh has no Mod Triple socket. The direct-cable test uses the
default static mesh and exercises the hidden, connected and removed states.
