# The editor

The editor is where a scene is made, played and inspected. It is a library over the engine (`VishengineEditor`), so a
game can have one of its own with its components and its systems in it: see [Game.md](Game.md).

## Using it

The window has the **Hierarchy** (the tree of the scene), the **Scene** viewport, the **Inspector** (the components of
the selected entity, with the **Scene Settings** in a tab behind it: the sky, the fog, the exposure, the physics), the
**Console** (the log) and the **Content Browser** (the folder `Assets/`). Panels can be closed and moved; *View > Reset
Layout* puts them back.

| To | Do |
|---|---|
| Look around and fly | Hold the right mouse button, then W A S D, Q / E |
| Change the speed of flight | Right mouse button and wheel |
| Pan, zoom | Middle mouse button, wheel |
| Select | Click in the viewport or in the Hierarchy |
| Move, rotate, scale | W, E, R (T: along the world or along the entity) |
| Scale and keep the proportions | R, and drag the middle of the handles |
| Snap while moving | Hold Ctrl |
| Delete, clear the selection | Del, Esc |
| Create an entity | The **+** of the Hierarchy, or right click in it |
| Add a component | *Add Component* in the Inspector |
| Add a model | Drag it from the Content Browser to the viewport, or double click it |
| Set a field that refers to an entity | Drag the entity from the Hierarchy to the field |
| Save the scene | Ctrl + S, *File > Save Scene As...* |
| Open a scene | Double click it in the Content Browser |

*Help > Controls* has the same list. The *Debug* menu has the profiler, the culling view, and what the debug lines show:
see [Rendering.md](Rendering.md).

### Playing

The toolbar runs the scene:

| Button | What happens |
|---|---|
| Play | The simulation starts, and the systems of the game with it |
| Pause | Both stop where they are |
| Step | One step of the simulation, and one frame of the game |
| Stop | The game ends, and the scene is again as it was before Play |

A scene is not saved while it is played, because the game has changed it: what is changed in the meantime goes at Stop.

The game hears the mouse and the keys only while the cursor is over the viewport, and not while the camera is moved.
While a text is being written the keys are of the text.

## How it is made

`EditorApplication` has an `Engine` and calls the phases of its frame, as `Game` does, with its own systems between
them:

1. the click in the viewport becomes a request (`PickRequestSystem`), and the camera moves (`EditorCameraMoveSystem`);
2. `PlaySession` runs the game, if the scene is being played;
3. the engine simulates and draws;
4. the entity under the click is selected (`PickSelectionSystem`);
5. `EditorLayer` draws the menus and the panels over the images of the scene.

The engine never knows the editor. The two talk as everything else does, with components and resources: the selected
entity has a `SelectedTag`, `ScenePanelInputState` says where the viewport is.

- **A panel** is a class with one function, `OnRender`. It reads and changes the registry directly, and what it changes
  is used in the next frame. It never calls a system.
- **What needs the whole application**, as opening a scene or Stop, is an event (`EditorEvents.h`), delivered at the
  beginning of the next frame, when no system is running.
- **The Inspector and the Scene Settings** draw what is registered, from its description, and know no component: see
  [Reflection.md](Reflection.md). Only the name, the transform and what is drawn have sections of their own.
- **Play and Stop** (`PlaySession`): at Play the scene is written as the text of a scene file, in memory, and at Stop it
  is read back. So what a scene file does not have, as meshes made by code, does not come back.
- **The octree** (`SpatialSystem`) finds what has no mesh to click on, as lights. Only the editor keeps it up to date.

| Folder | What it has |
|---|---|
| `Editor/Panels/` | The panels |
| `Editor/UI/` | What the panels share: theme, widgets, drag and drop |
| `Editor/Systems/`, `Editor/Components/`, `Editor/Resources/` | The part of the editor that lives in the scene |

**To add a panel**: a class that derives from `IPanel` in `Editor/Panels/`, a member of `EditorLayer`, its call in
`OnRender` and its item in the menu *View*. Use `EditorWidgets` for the controls, so that it looks like the others.
