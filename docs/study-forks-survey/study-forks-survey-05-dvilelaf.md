Part of [study-forks-survey](../study-forks-survey.md) · section 05

## 4. dvilelaf (PRs #68, #69, #70)

| Branch / PR | Commit | What | Ours | Tag |
|---|---|---|---|---|
| `fix-avplayer-stop-hang` / #68 | [`42b2afb`](https://github.com/dvilelaf/medievil_2019_pc_port/commit/42b2afbe694b8013e4b91dfb4e9c4b5973b8171d) | Rewrites `Kernel::Thread` (`gpu/shim/core/libraries/kernel/threads.h`); details below | **New** on both branches: `threads.h` unchanged since upstream (`git log deck-lab -- threads.h`: last `a7cf186`) [code] | both |
| `linux-mesa-radv-note` / #69 | `57e9b99` | README: Mesa 25.0.7 RADV presents only black (all-zero display buffer); 25.3 works | Already noted in plan-linux-deck.md 1.4. The user's Deck is SteamOS 3.9.5 / RADV 26.2 (`a82287f`): does not apply | Deck (info) |
| `linux-readme-accuracy` / #70 | `1f0d38b` | README: GCC 14 fails on `actor_hook.h:26`, Vulkan headers 1.4.363 needed | Already in plan-linux-deck.md 1.1 | — |

PR #68 in detail [code]:
- A thread joining itself returns at once and its owner joins it later; it never detaches.
- One joiner at a time (`join_mutex`), with the self check made on an atomic id before the lock.
- `Stop()` requests the stop through a saved `stop_source` without waiting for another joiner.
- `Joinable()` means "started and not finished".
- The destructor detaches only a thread destroying its own object.

Evidence: tested on Linux, CUSA12982 01.00: seven starts in a row on llvmpipe, and several on RADV (RX 6800 XT, a
Ryzen 7000 iGPU), every one past the intro and into the crypt; later movies stop fine [msg].

**Compared with spacepepperoni's `0ddcabc`** [code]:
- `0ddcabc` keeps the self-detach (behind `try_lock`).
- `0ddcabc` reads `thread.joinable()` and `get_id()` outside the lock while another thread may be joining the same
  `std::jthread`, which is a data race.
- `0ddcabc` adds no stop-without-join.
- PR #68 removes all three.
- **Port #68**, not `0ddcabc`. Keep spacepepperoni's `0deb475` (notify queues before join) and `e88bf70` (never
  0 channels) as separate commits; they touch other code.

Our native Deck runs played the logo movie and went on into gameplay (`data/deck-native-2.log:389` onwards) [log].
The hang depends on timing, so those runs do not show the bug is absent [inferred].
