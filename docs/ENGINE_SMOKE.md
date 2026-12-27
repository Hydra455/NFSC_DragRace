> Release cleanup: F10 smoke overlay and F11 / Ctrl+Shift+I menu input
> diagnostics described below are historical and have been removed.
> The smoke effects and input recovery services remain active.

# Engine-blow smoke V9

The user's V2 screenshots show a resolved effect key C9FBD50F, FX1, nonzero blown packet/render counts, and NO ENGINE ANCHOR with A0/E0/C0. This establishes that the patch reaches the blown render path and resolves an effect link, while no engine emitter node reaches the native particle update. It does not establish that particle creation or rendering works.

## Correct engine-position fallback

V2 incorrectly interpreted connection +0x90 and +0xA0 as bounding-box minimum and maximum corners. They are the first two wheel position vectors. The CarRenderConn constructor at VA 0x7E66C0 copies four wheel vectors starting at connection +0x90, along with wheel radii at +0xD0. In particular, equally high front wheels have equal Z values. V2's positive-height requirement rejected them before any allocation was attempted.

Carbon's CarRenderInfo::InitEmitterPositions at VA 0x7CC670, switch case 9 at VA 0x7CC944, computes the default engine point from these first two wheel vectors. The calls at 0x7CC94F and 0x7CC95D sum them and multiply by 0.5. The subtraction at 0x7CC969 produces first minus second. The instructions at 0x7CC981 through 0x7CC998 add its Y component times the float constant 0.2 at VA 0x9C7950 to the midpoint's Z coordinate. V3 uses this same formula with no ordering or height requirement:

x = (wheel0.x + wheel1.x) * 0.5
y = (wheel0.y + wheel1.y) * 0.5
z = (wheel0.z + wheel1.z) * 0.5 + (wheel0.y - wheel1.y) * 0.2

V3 fills only an empty connection engine-effect list. Existing engine markers or explicit positions still take priority. Nonfinite or excessively large wheel coordinates are rejected. The node is allocated from Carbon's existing pool, constructed with its native effect constructor and linked into its engine-effect list, preserving native cleanup ownership.

## Packet and particle update

The local player's Drag failure flag is applied in the shared vehicle packet routine at VA 0x700E10 and reapplied after the derived damage-vehicle routine at VA 0x7015B0. Both original-call chains are preserved. Other cars are not assigned the player's failure flag.

After CarRenderConn::UpdateEffects at VA 0x7D5DF0, a stopped, missing or different engine effect receives a native VehicleRenderConn::Effect::Update at VA 0x7BF2A0 with Carbon's world-matrix pointer (+0x110), velocity pointer (+0x34), frame step and scale. The effect link comes from EngineBlownEffect, with fxcar_engineblow1 used only when the link is empty and that collection exists. Exhaust emitters are not changed.

Effect::Update caches the key at node +0x54 before creating the particle object at +0x50. When creation fails, that key is cleared for retry. A live emitter already running the requested key with its enabled flag set is not updated twice. Carbon's native start and stop routines set and clear bit 0x10 in particle +0x18. The patch leaves the existing failure text animation and results timing in place. All function addresses use mapped/executable-memory checks; no executable hash or stock-byte restriction is added.

## Diagnostics

F10 toggles the existing shift-message group for diagnostics. Counters are cumulative since launch: P counts shared packet calls, D derived packet calls, L local-car matches, B mod failure flags written, R vehicle FX calls and F blown-packet FX calls. A/E report anchors and particle objects in the latest processed blown packet. K is the effect key. FX is Carbon's particle-enable flag, sampled only after a blown render packet reaches the patch and never changed. The displayed stage remains the latest attempted blown-engine update until another attempt occurs. Native AI failures can also reach the FX callback, so the latest stage is an observation rather than proof of visible player smoke.

H identifies the anchor source or reason for a skipped allocation: 0 none, 1 existing emitter, 2 model marker, 3 explicit emitter position, 4 wheel fallback, 5 no CarRenderInfo, 6 invalid wheel coordinates, 7 allocation failure. An anchor created through H4 will report H1 on subsequent frames because it is now an existing native-list entry.

## Results transition lifetime

The user confirmed V3 renders smoke and reported that the crash occurs as race results open. No crash dump or faulting instruction is available, so this report alone does not establish a specific invalid access. V4 changed the smoke lifetime at this handoff, but the user reported the same results-time crash. The crash instruction is still unknown.

Only nodes allocated by this mod enter a fixed 64-slot ownership table. A hook on the native effect destructor at VA 0x7BF190 forgets a node before forwarding to the existing native destruction chain. Thus a node already removed by Carbon's list cleanup cannot later be freed again by results cleanup.

BeginResults marks the current launch as retiring, then clears each ownership entry, unlinks its node and invokes the native destructor before freeing the node through the same pool/free operation as Carbon's own list cleanup (VA 0x609E80, pool VA 0xA99720, size 0x60, flags 0). Native list cleanup at VA 0x7D3070 performs this same unlink/destruct/free order. The effect destructor detaches the particle's callback via VA 0x740280 before destroying the particle object. No raw particle object is freed directly by the patch.

V5 queues completion in the HUD callback. The race-status update hook processes that queue after the original race-status update returns, provided no HUD update callback is active and the status, launch, binding, event and game state remain valid. Smoke cleanup, racer failure/timer flags and HUD removal precede the camera and PostRace calls. The ordinary HUD release path also retires smoke. Cleanup is idempotent and only touches tracked nodes. No connection or effect pointer is kept after native destruction. A dispatch guard suppresses duplicate or nested camera/results hooks. Requests wait while paused and are cancelled after launch/binding changes.

Packet flag injection and fallback node creation/update stop once the launch retires. This gate uses the launch serial rather than the binding generation: a player-binding reset during results must not reopen smoke creation. A later race launch permits smoke again. Original native update callbacks still run. The changes do not disable other mods' hooks or remove emitters allocated by other owners.

V4 also removes the diagnostic child-emitter pointer walk. The screen reports A and E without dereferencing the internal emitter child list.

## Validation and limits

The equal-height fixture uses front wheels (1.35, 0.8, -0.25) and (1.35, -0.8, -0.25). The expected native point is (1.35, 0, 0.07). V2 rejects this fixture because its supposed bounding-box height is zero. V3 allocates and links an engine node, then advances the mocked particle update to the running state. Tests also cover preserved markers, skipped/stopped/normal native FX updates, a competing damage effect, cached creation failure, retry recovery, absent effect data, missing world transform, a different car, event changes, diagnostic key toggling, invalid wheel coordinates and pool allocation failure.

Portable tests use mocked native calls and do not render Carbon particles. The 64-bit harness keeps the mocked effect pointer separately because Carbon's actual pointer/key fields use a 32-bit layout. V3 visibility is user-confirmed. V6 crash resolution is user-confirmed. V8 Visual Studio compilation and in-game menu-input recovery still need verification. Portable lifetime tests cover native destruction before results, explicit results cleanup before native cleanup, repeated calls, stale packets, changing bindings during results, restarting and preserving an unowned emitter. SmokeResultsTests.py compiles the actual HUD queue, dispatch and release blocks plus the race-update dispatch prefix with native-call mocks, checking deferred execution, cleanup order, hook reentry, pause and stale-request cancellation. No live Carbon process is available here.

## Transition exception observer

ResultsWatch.h installs a vectored exception observer when a failure queues results. It watches access violations, illegal instructions, integer divide-by-zero and in-page errors on the queuing thread for ten seconds. It reports at most once per armed transition, using fixed stack buffers. The report includes the last marked phase (queued, smoke cleanup, racer failure, timer, racing flag, HUD removal, camera, native results or returned), exception code, module-relative offset, absolute instruction address, memory access details and EAX/ECX/EDX.

This observer is first-chance reporting, so the exception could still be handled by the game. It always returns EXCEPTION_CONTINUE_SEARCH. It neither replaces other handlers nor swallows exceptions, writes logs, saves dumps or transmits data. A new race launch or a cancelled pending transition disarms it. ResultsWatchTests.cpp checks inactive, expired, wrong-thread, unrelated-exception and repeated-report filtering, plus the reported module/offset fields. These are portable API mocks, not a live Windows exception test.

## V6: reported native null dereference

The user supplied the V5 report: phase after native results returned, code C0000005, module nfsc.exe, offset 00184130, instruction address 00584130, read access at 00000000. Reference-executable inspection locates this in the function starting at VA 0x5840F0:

- 0x584128 loads EDI from global 0xA97814.
- 0x58412E clears ESI.
- 0x584130 reads ECX from [EDI + ESI * 4].

Thus the report directly identifies a missing global array at this access. The earlier smoke cleanup and results calls had returned by the time the exception was reported. This does not establish why the array was missing or rule out an earlier state/ownership problem.

The function's queue-count and pop operations occur before 0x584128. The remaining tail checks each input object's enabled state at +0x26C via 0x678960, disables input for a drained screen stack with 0x694A50 and resets input through 0x6891E0. An adjacent native routine already checks both the global array and its first object before resetting input (VA 0x5840B6 through 0x5840C5). Native frontend teardown explicitly clears the global at VA 0x598688.

V6 chains a mid-function hook at RVA 0x184128. A pointer-only predicate checks the array at RVA 0x697814 and its first entry. The x86 stub saves EFLAGS and all general-purpose registers around that predicate. If input exists, it restores the saved state and jumps to the MinHook trampoline, preserving the existing native/modified tail. If input is absent, it restores the same state and jumps to the normal epilogue at RVA 0x184158 (pop EDI, pop ESI, ret 4). Queue work is not skipped, and no fabricated input state or exception-swallowing recovery is used.

The guard also covers a null first entry, which would otherwise fail inside 0x678960. It assumes a nonnull array points to valid native storage, as does the neighboring native check. It does not repair corrupt pointers or reconstruct a missing input system. The native mapped/code checks include the new hook, epilogue and data slot; no stock-byte or executable-hash restriction is added.

ResultsInputGuardTests.cpp exercises the predicate and queue-order scenarios with native-state fixtures. ResultsInputGuardAsmTests.py assembles the actual MSVC hook instruction body as x86 and models its instructions with a clobbering helper call, checking both jump destinations plus register, EFLAGS and stack preservation. The test does not execute MinHook or Carbon. Live results display, menu input and restart remain to be verified by the user.

## V7: one-time menu activation after failure

The user confirmed that V6 does not crash, and clarified that menu keys fail only after a blown-engine result. V6 protected a missing input pointer but did not ensure that an existing input controller is active once the results menu appears.

The +0x26C field is an enabled state, not a blocking reference count. Native input dispatch at VA 0x6962B0 exits when it is zero; 0x695B22 and 0x67B5C0 also gate input work on it being positive. The setter at VA 0x694A50 writes 1 for true and 0 for false, resets device state and refreshes the input manager. The earlier wording describing this as a block count was incorrect. No counter decrement/release replay is implemented.

ProcessPendingResults arms recovery before the results handoff. A new hook on the frontend frame wrapper at RVA 0x172280 forwards the existing update chain first. It then verifies that its frontend instance still matches the live global at RVA 0x697A78, that the input array and first controller exist, and that native package count (RVA 0x1EC010, threshold 100) is positive. That native count includes loaded packages with priority below 100 and pending package operations. Pure HUD packages at priority 102 do not qualify. The input controller is re-read after counting to avoid acting on a replaced controller.

Only an armed recovery can change input. Once an interactive frontend is present, the request is consumed. If the existing controller is disabled according to RVA 0x278960, the native setter at RVA 0x294A50 enables it. Already-enabled input is untouched. Recovery waits through absent input or a screen-less frame and is cancelled by BeginLaunch. It does not initialize an input object, invent an action map, simulate Enter or continuously override later input changes by other code.

F11, sampled from the frontend frame hook, displays the pending request, enable count, native package count, enabled state, player slot (+0x268), action-map/listener pointer (+0x270), input array and controller addresses. The dialog writes no file. Native input dispatch also depends on the slot and action map; an enabled controller alone does not prove that controls work. This diagnostic is retained for a remaining binding/focus problem.

Tests call the actual recovery function and frame hook with native API mocks. They cover delayed input/menu availability, one enable and no repeated override, cancellation, already-enabled input and pointer replacement. The results integration test checks that the real failure handoff arms recovery. Existing null-guard assembly/context, smoke lifetime, deferred-results and compatibility checks still pass. Live results, pause-menu controls and restart remain unverified for V7.

## V8: alternate recovery callbacks and independent hotkeys

V7 still left menu controls unresponsive, and the user saw no F11 dialog. Both features depended on its frontend wrapper callback. The report does not prove whether that wrapper was bypassed, but it makes an independent observation path necessary.

V8 retains the wrapper as one service route and adds ServiceUiRender after the original BeginRenderHook (RVA 0x1982C0), including when the Drag HUD is no longer ready. This is the existing hook that drives the visible failure banner. ServiceRaceUpdate runs after the original race update and pending-results check, except on the invocation that dispatches results itself. Either service can attempt recovery without the wrapper being called.

An atomic recovery epoch and a thread-local owner epoch restrict native input calls to the thread that armed the current failure recovery. A callback on another thread only increments its atomic service counter. Launch cancellation invalidates the epoch. This avoids invoking frontend/input mutations from a render or diagnostic thread that does not own the handoff.

The existing runtime worker remains alive after hook installation to poll F11 and Ctrl+Shift+I every 50 ms while the game owns the foreground window. It displays a fixed-buffer V8 diagnostic through MessageBoxW. ReadProcessMemory obtains the native pointer/field snapshot without dereferencing game pointers on the worker. Controller enabled state and player slot remain -1 if unreadable; an interactive count of -1 means recovery has not sampled it. Native interactive-package counting and enabling run only through the recovery service on its owning thread. No file is written and no game function is called from this worker.

MenuInputDiagnosticTests exercises the actual polling loop through Windows API mocks with wrapper/render/race counters all zero and native input API pointers null. Both shortcuts produce a dialog; a held key does not repeat, and another foreground process suppresses polling. Snapshot tests cover absent and unreadable pointers. ResultsInputGuardTests checks alternate services independently of FrameHook, ownership rejection and later recovery. The smoke/results integration test covers the actual updated race-service dispatch prefix. All 16 portable C++ tests plus deferred-results, assembled guard and compatibility checks pass. These tests do not establish that Carbon restores the user's menu bindings; the V8 dialog is intended to identify any remaining disabled, missing-controller or action-map state in the live game.

## V9: pool RVA error and frontend input corruption

The user's V8 diagnostic reads pending 1, native enables 0, wrapper callbacks 0, UI render 30584 and race 1847. The input array/controller/action map are zero, with enabled/player slot -1. The frontend and core are nonzero. The user reproduced this with only Drag Race installed. This confirms that enabling an existing controller cannot handle the observed state; it does not by itself prove a teardown call occurred.

Inspection found that both EnsureEmitter and BeginResults used gBase + 0x697720 for the pool. At the reference image base 0x400000 this is VA 0xA97720. The correct native pool is VA 0xA99720, or RVA 0x699720. Native emitter allocation at VA 0x7CCEF4 loads ECX with 0xA99720 before calling 0x60BA70 at 0x7CCEF9. Native cleanup at VA 0x7D3096 uses the same ECX value before calling 0x609E80 at 0x7D309B. Both paths use node size 0x60. Earlier documentation saying the patch used the same pool as native cleanup described the intended behavior, not the actual incorrect operand.

The allocator at 0x60BA70 checks a size-indexed free-list head. An empty head can call 0x60A020, which calls pool reset 0x609D20 when uninitialized. Instructions 0x609D24 through 0x609D43 clear 64 DWORD entries starting at the supplied pool base, plus two other table ranges. With the incorrect pool, the first range includes input global 0xA97814 at offset 0xF4. With the correct pool it does not. This is a demonstrated corruption path consistent with both the missing input array and the earlier crash at 0x584130. No live trace of this specific user's reset call is available.

V9 introduces one PoolRva constant with value 0x699720, used by allocation and explicit cleanup. The startup data check verifies that the pool address is mapped, as for the other required native data slots. It does not compare the executable with reference bytes. All existing hook chains and owned-node lifetime behavior are retained. The input recovery cannot reconstruct corrupt state; a complete process restart is required when testing this correction.

The old allocator test ignored its pool parameter and the free test asserted the same erroneous literal as the implementation. The updated test models the native reset's first free-list range, checks a sentinel at the frontend input-array location, and independently expects VA 0xA99720 minus preferred image base 0x400000 for allocation/free. A mutation restoring the old pool address fails the sentinel check.

EnginePoolReferenceTests.py takes an explicit reference executable path. It parses PE32 section mapping, decodes the native allocation/free pool immediates and relative call targets, verifies node size and reset-loop bytes, and compares the source PoolRva. It proves the old reset range contains the native input global and the corrected range does not. This development-only test also rejects a mutation restoring the old address. The reference executable is not included in the archive and these instruction assertions are never applied to a player's executable at startup.

All 16 C++ programs, smoke/results integration, x86 guard context, compatibility tests and the offline pool reference test pass. No live Carbon or Windows Visual Studio build runs here. V9 menu behavior still needs user verification after a fresh launch.
