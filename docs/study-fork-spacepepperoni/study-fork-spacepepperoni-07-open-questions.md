Part of [study-fork-spacepepperoni](../study-fork-spacepepperoni.md) · section 07

## Open questions

- Did the user's upstream 1.3.8 Proton test use 1080p output? If so, suspect 1 for the black screen gains weight.
- Which SteamOS and Mesa did the fork's author use? `717338d` says SteamOS RADV lacks `sampler2DViewOf3D`. Our run 1
  log does not show the features (Code 2 fixes that).
- Is "pyro" a Steam Deck or another Van Gogh machine? The messages say "the Deck's APU".
- The fork's issue #7 (Mausoleum lights pink or washed out at random, Deck and ROG Ally) is open on their side. Check
  ours there on the Deck before porting any of their data-path changes.
