"""Release regression: no menu or smoke diagnostic hotkeys or polling worker."""
from pathlib import Path
root=Path(__file__).resolve().parents[1]
src=root/'src'
runtime=(src/'Runtime.cpp').read_text()
guard=(src/'ResultsInputGuard.h').read_text()
project=(root/'NFSC_DragRace.vcxproj').read_text()
assert not (src/'MenuInputDiagnostic.h').exists()
assert 'MenuInputDiagnostic.h' not in project
assert 'menu_input_diagnostic' not in runtime
assert 'InstallRuntime();\n        return 0;' in runtime
for p in src.iterdir():
    if p.suffix not in ('.h','.cpp'):continue
    text=p.read_text()
    for name in ('VK_F10','VK_F11','menu_input_diagnostic','DiagnosticLabel','SmokeDiagnostics','smokeDiagnostic'):
        assert name not in text
    assert "GetAsyncKeyState('I')" not in text
for word in ('frameServices','renderServices','raceServices','lastScreenCount','repairs'):
    assert word not in guard
assert 'std::atomic<unsigned> recoveryEpoch{};' in guard
assert 'ownerEpoch=++recoveryEpoch;recoveryPending=true;' in guard
assert 'RecoverMenuInput(feng);' in guard
assert 'setEnabled(input,true);' in guard
assert 'ServiceUiRender()' in guard and 'ServiceRaceUpdate()' in guard
assert 'EnsureEmitter(connection);' in (src/'EngineSmoke.h').read_text()
assert 'UpdateFailedEngine(connection,step)' in (src/'EngineSmoke.h').read_text()
assert 'GetTickCount64()<shiftUntil ? shiftLabel : nullptr' in (src/'NativeDragHud.h').read_text()
print('Both diagnostic hotkeys, overlay and worker removed; native recovery and engine smoke retained.')
