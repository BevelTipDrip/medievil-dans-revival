Part of [study-mouse-input](../study-mouse-input.md) · section 09

## 8. Open questions

1. Does `[SystemSettings]` reach `PS4.EnableMouse` before the PS4 application and the pad opens read it (step 1)? **Yes (T-MS1).**
2. Does the camera follow control rotation for yaw, and how much lag does its spring add to an exact input?
3. Pitch: control rotation or the stick-position offset? **Neither for the mouse: free areas integrate the
   stick into TargetLookUpAxisValue, Dan-cam uses stick x 40 + Pitch; the mouse writes those (T-MS8 to T-MS10).**
4. Does the character call `AddControllerYawInput` every gameplay frame, including with the stick at rest (needed
   for the hook to carry mouse yaw), and never while paused or in cutscenes (needed for the mode signal)?
5. The Slate cursor's coordinate space and clamping at 4K output; where it starts.
6. SDL3's raw-input registration flags in relative mode, and its cost with an 8000 Hz mouse.
7. 01.00: every guest address above is 01.02. Both eboots contain the strings (`PS4.EnableMouse` at SELF offset
   63858698 in 01.00, 63872650 in 01.02); the sites need the same byte-checked mapping 01.02 got.
