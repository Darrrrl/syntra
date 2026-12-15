# Session A status (Engine & Core)

## Done
- Step 0: repo created, plan and layout pushed, labels created.
- M0 (PR a/m0-bootstrap): CMake + CPM (JUCE 9.0.7, Catch2), `syntra-juce` shared module lib, presets (debug/release/rtsan),
  CI (Linux/Windows/macOS + RealtimeSanitizer job), clang-format.
- Contract code: project model + typed wrappers + XML round trip + migrations, EngineFacade, FakeEngine,
  ProcessorRegistry, BuiltinProcessor, TestToneInstrument, MCP ToolRegistry + UiBridge, PluginManager stub.
- Real engine core: Renderer (lock-free snapshot handoff, command queue, meters, transport clock), Engine
  (device callback, processor pool, model listener). Temporary M0 window plays the test tone from the keyboard.
- 24 tests, passing in debug and under RTSan locally.

## In progress
- Waiting for CI on the M0 PR.

## Next (M1)
- Sequencer (pattern mode), mixer inserts, .snt save/load + autosave, `syntra-cli render`, MCP server v1.

## Notes for Session B
- Build instructions are in CLAUDE.md. Develop the UI against `createFakeEngine()`.
- `src/ui/MainComponent.*` and `src/app/Main.cpp` are temporary M0 code from A; replace them freely.
- Register your instruments in a `registerInstrumentBuiltins()` function and call it from `src/app/Main.cpp`.

## Known issues
- `previewFile`, `getSlotProcessor`, `startMidiLearn` are stubs until M1/M3/M4.
