# Engine releases

One section per release, written when the work lands. `publish-engine.sh`
uses the section for the version (`r<N>`) as the GitHub release body, and the build names
itself after the top heading.

## r19

- Turning the camera with the mouse no longer reveals the menu bar or the Dock or fires a hot
  corner (Subnautica 2). The pointer stays in the middle of the picture while a game holds it;
  View › Release Pointer (⌘⌥P) frees it, and a click in the game takes it back.
- Genshin Impact no longer freezes or turns white after Spotlight or a switch to another app in
  full screen.

## r18

- Celeste's macOS version starts. It showed a Dock icon and quit. Other macOS games built on the
  same Mono launcher are covered.

## r17

- Jurassic World Evolution 2 starts. It crashed about 10 seconds after launch, before its
  window. Other games that run their work on fibers are covered.

## r16

- The engine download no longer includes files from Apple's Game Porting Toolkit. DirectX 12 and
  DLSS work as before once the toolkit is installed.

## r15

- macOS versions of games that start through a script now launch (Celeste, Terraria). They showed
  a Dock icon and quit.
- A Steam helper that starts while the Mac is busy no longer crashes or runs without its window
  (the in-game overlay beside Counter-Strike 2).
- A game's macOS version no longer receives Steam's own launch words as arguments.

## r14

- Steam no longer freezes after a day or two of running (its window stopped answering and the
  client restarted itself). Any program that opens many COM apartments is covered.
- Opening the Steam overlay in a game no longer stops Steam's background service.

## r13

- Steam shows NW.js and RPG Maker games on the native runner as running, counts their playtime,
  and no longer reports "failed to start" when they close.

## r12

- NW.js games whose package name is not ASCII no longer crash at launch (A Simple Life with My
  Unobtrusive Sister Demo). Programs can create files and folders whose names macOS refuses.

## r11

- Runs on Intel Macs, with DXMT, DXVK and wined3d. D3DMetal stays Apple silicon only.
- SnowRunner starts. It crashed about 30 seconds after launch on every Mac.

## r9

- Video plays in Unity games whose title clip decoded nothing (Umamusume: a white screen after the
  Cygames logo). Unity's VideoPlayer flushes its H.264 decoder right after setting the output type,
  before the first frame; GStreamer's `vtdec` sets its flushing flag on that flush-start and clears it
  only when a live VideoToolbox session drains, so a decoder flushed before its caps dropped every
  frame of the stream. A transform flushed before its first buffer now sends no flush events.
- A decoder that is given thirty buffers and produces nothing says so, once, at the error level every
  log carries (`transform … decoded none of N buffers (video/x-h264 -> video/x-raw)`). Sevoflurane
  reads the line and offers the game the other video decoder.
- A program's env file is also looked up by its install folder: `apps/<folder>/<exe>.env` for the
  lower-case names of its own, parent and grandparent directories, applied after `apps/<exe>.env` so the
  nearest folder wins, and `SEVO_LOADER` is read the same way. Two games that ship the same exe (every RPG
  Maker game is `game.exe`) each keep their own settings and Dock identity.
- The `sevo:gfx` line names the renderer that drew from the file its d3d module was mapped from, with
  that file's hash: a game pinned to DXMT over a D3DMetal engine now reads `renderer=dxmt source=payload`
  instead of the engine's staged renderer, so the app's run records and the shared statistics group
  runs by what rendered them.
- The presenter's Lanczos final pass is Apple's `MPSImageLanczosScale` with clamped edges, writing the
  drawable directly (the layer is no longer framebuffer-only). Measured against the former two-pass shader
  on real frames at ×2 to 5K: the same picture to one level, at about half the GPU time
  (`bispectral/presenter/correctness/compare`).

## r8

- Runs on macOS 26. Every binary in the engine is built for macOS 26 (`build-macos/macos-min`),
  where the earlier releases asked for the macOS the build Mac ran, 27, and dyld refused
  `ntdll.so` at bottle creation on Tahoe. Packaging refuses an engine with any binary built for a
  newer macOS. `pipe2` and libinotify's `fdclosedir`, which macOS 27 and 26.4 add, are left out
  at configure, and their fallbacks run instead.
- Steam's screenshot key works in OpenGL games. `wglGetProcAddress` gives the ARB vertex buffer
  functions on any GL 1.5 context, core profile included, as Windows drivers do; Steam's overlay
  asks for `glMapBufferARB` by that name, and without it every capture failed.

## r7

- An inactive program's topmost windows stay below the Dock. A game's fullscreen-mode window is
  topmost, and after a switch to another app it still covered the Dock and took the clicks meant
  for it; the level above the Dock is now for the active program only.

## r6

- Every native macOS game runs under `sevo-native-supervisor`, which owns Steam's waiter and the
  game's process group. Steam's Stop, the app's stop, an app quit and an engine switch end the
  game and everything it started; a game that restarts itself or hands off from a launcher stays
  one session; a game whose hardened runtime refuses the Steam bridge is still stopped cleanly.
- A macOS game's run ends with the game's own exit code, so a crash reads as one.
- A macOS game launched a second time starts with its Steam connection like the first time, and
  launch entries naming the executable inside a bundle run that exact executable, whatever their
  case.
- The Steam bridge checks every request in full before Steam sees it, names Steam's interfaces
  by handles the game cannot forge, sizes networking option arrays by their counts and refuses
  options that carry pointers.
- A Steam helper that vanishes or stalls makes a game's Steam call fail within its deadline;
  it never ends or hangs the game.

## r5

- Engines are regular releases again, named r<N>; the manifest names each one for every app.
- A macOS game whose Steam launch names the executable inside its bundle (Fluffy Store, among
  others) starts natively like one Steam shell-opens as an `.app`, instead of failing silently.

## b4

- A native macOS game launched from Steam leaves nothing behind: the process Steam created runs
  `sevo-native.exe` as the game's waiter (swapped in by ntdll for the program the server names),
  so Steam's shell-open of the `.app` no longer starts an Explorer window that outlives the game.
- The Steam bridge's helper ends itself once the game's last connection closes, so Steam shows
  the game stopped within seconds of it quitting.

## b3

- Native macOS builds of Steam games run through the bottle's own Steam. With
  `SEVO_STEAM_PLAY=1` in `steam.exe`'s environment the client's dormant Steam Play system is
  switched on as `steamclient64.dll` loads, so a game mapped to the app's macOS tool gets its
  macOS depots on install and update. When Steam launches such a game (shell-opening its
  `.app`), the dock shim runs the bundle's executable natively, arm64 first, as a child of the
  process Steam created, which waits as `sevo-native.exe` so Steam tracks the game until it
  quits; the Windows client's files get their executable bits. Only apps Steam maps to the
  macOS tool are handed off.
- The Steam bridge: such a game's `libsteam_api.dylib` finds `steamclient.dylib` through
  `libsevosteamipc.dylib` and reaches the signed-in Windows client through
  `sevo-steambridge.exe` in the bottle, which loads the real `steamclient64.dll`. Every
  Steamworks interface version in SDKs 0.99u through 1.65 is served, generated from the SDK
  headers with struct layouts converted between the two ABIs; achievements, stats, Remote
  Storage saves, callbacks and async call results work; workshop tags, networking message
  buffers and game-side listener objects are not bridged yet (`steam-bridge/REPORT.md`).
  When the helper cannot start, the game runs without Steam after one wait of at most
  30 s. Engines declare it as `steam-play-macos`.

## b2

- A frame limiter for every game the engine presents: Metal (D3DMetal, DXMT, DXVK over
  MoltenVK) and OpenGL, with or without the upscaler. View › Frame Rate Limit (Off, 30, 40,
  45, 60, 90, 120) switches it in a running game; `SEVO_FPS_LIMIT=<n>` or
  `Mac Driver\FrameRateLimit` sets it from the start. Frames leave on fixed deadlines, so
  the rate holds without drift, and the frame-rate counter names the limit beside the number.
- View › Overlay Detail: the frame rate alone, the frame-time card, or the card with a row
  for the game's CPU, the GPU's load, the Mac's power draw and its CPU temperature, read twice
  a second off the game's threads (`SEVO_OVERLAY_LEVEL=1|2|3`, `Mac Driver\OverlayLevel`).
- A program's own menu bar in the macOS menu bar, between the app menu and View, behind
  `SEVO_MENU_BAR=1` or `Mac Driver\NativeMenuBar=Y` and off by default. The strip in the
  window is gone while the program's geometry stays as on Windows; menus show the program's
  check marks and disabled items as it sets them when a menu opens, Ctrl+letter shortcuts
  appear as their Command equivalents, and a modal dialog disables the menus as it disables
  the window. A choice reaches the program as its own menu bar would send it: by id, or by
  position and menu for a menu set to notify by position. The driver's View menu reads
  Picture when the program has a View of its own.
- HEVC video through Media Foundation's decoder transform: a program that finds its H.265
  decoder through `MFTEnumEx` or creates `CLSID_MSH265DecoderMFT` gets winegstreamer's, which
  decodes through VideoToolbox in hardware. The source reader already played HEVC files.
- A game pinned to DXMT while its bottle runs another renderer starts: DXMT's `winemetal.dll`
  used to fail to initialize, because its unix half was looked for beside the pinned DLLs
  rather than in the engine.
- Controllers reach games with winebus's SDL bus off (`Enable SDL`=0) or failed to start: the
  IOHID bus keeps an Xbox or 8BitDo pad it used to drop as a duplicate of SDL's. The Xbox One
  S, Elite 2 and Adaptive controllers over Bluetooth LE (0b20, 0b22, 0b21) and the Adaptive
  wired and over Bluetooth (0b0a, 0b0c) count as Xbox pads, ids as SDL lists them.

## b1

The first public beta of Dormison: Wine 11.16 with wine-staging 11.16, plus the changes
Sevoflurane needs to run Windows Steam games on an Apple silicon Mac.

- `sevo-fpsunlock.exe`, Genshin Impact's frame-rate cap raised from beside the game: a two-megabyte
  program and stub DLL (genshin-fps-unlock's UnlockerStub, MIT) the app starts 30 seconds after the
  game appears, aiming for the frame rate set in Settings › Games, 120 by default.

- Graphics through DXMT (Direct3D 10/11), DXVK over MoltenVK, D3DMetal from Apple's Game
  Porting Toolkit 3.0 and 4.0 (the user's own copy), or wined3d, chosen per bottle or game.
- Resizable game windows that keep the game's resolution and aspect ratio, with a
  present-time upscaler for Metal, OpenGL and GDI windows: Lanczos, MetalFX Spatial, Anime4K
  and CuNNy, switched from the game's View menu.
- Dragging a game window's corner keeps the picture on screen through the drag: the stage
  scales the last frame, the presenter holds its output resolution, and the program hears of
  the new size once, when the drag ends.
- A frame-rate counter and frame-time graph from the View menu, and per-run frame traces the
  app reads.
- Raw mouse movement for games that hold the cursor for mouse-look.
- msync+ synchronization, Dormison's fork of CrossOver's msync, with a wineserver that commits
  WaitAll sets whole. When a process dies, wineserver wakes every object it held, so a game
  that exits in the middle of setting an event cannot leave steam.exe asleep on it; `SIGUSR2`
  to wineserver sweeps for any sleeper left on an available object, wakes it, and says which
  object held it and who shares it.
- Per-bottle and per-game settings read from env files at each launch, so a change needs no
  Steam restart.
- Each game's title and icon in the Dock, and native macOS NW.js for supported RPG Maker MV
  and MZ games.
- CoreAudio streams that apply WASAPI per-channel volume, and a GStreamer media back end.
- View › Resizable Windows switches scaling on and off in a running game, and a short notice
  over the picture says when the upscaler runs and when a window is too small for it to.
- Native full screen keeps its top-edge title bar and menu bar for every game, so it can
  always be left.
- A program that crashes prints a `sevo:crash` line before its own crash handler runs, so
  Sevoflurane can tell a crash from a quit.
- `SEVO_CPU_COUNT` caps the processors a game sees, which lets Unity 5-era job systems rest
  on Macs with many cores.
- An idle `winedevice.exe` wakes 4 times a second instead of 250: its SDL bus polls every
  250 ms while no controller is open.

`git diff wine-staging-base` is the complete change; the README's "Changes from Wine" lists
it by area.
