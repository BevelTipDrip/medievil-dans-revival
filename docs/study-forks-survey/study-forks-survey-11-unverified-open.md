Part of [study-forks-survey](../study-forks-survey.md) · section 11

## Unverified / open

- **The eighth fork**: `forks_count` 8, 7 listed.
- **PR #61 never ran on NVIDIA or Windows.** The TAAU hashes are from their own dump. The PR does not say which game
  build (Porticus's other PRs used CUSA12982 01.00 and 01.02), or whether CUSA11227 shares the hashes. Check M1 (log
  the hash and the View-buffer size each frame) on our 01.02 before building on it.
- **Is the View-buffer layout per game version?** It is said to be UE 4.21's [msg]. Both of our eboots should be the
  same engine build [inferred].
- **Does the curve-injection bug show on our Windows `lab`?** The Windows pipeline binary cache may hide it on the
  user's PC. It would show on a fresh Deck build [inferred].
- **Is #74 (Iron Giant crash) on `lab`?** Unknown.
- **Why spacepepperoni dropped `c758207`**: no reason given.
