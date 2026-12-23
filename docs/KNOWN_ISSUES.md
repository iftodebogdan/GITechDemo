# Known issues

Defects waiting to be fixed. **Delete an entry when you fix it**, and add the ones you find. Suggested fixes are untried.

The [framework](../framework/docs/KNOWN_ISSUES.md) and the [engine](../framework/external/Synesthesia3D/docs/KNOWN_ISSUES.md) have their own lists.

| Where | Problem | Suggested fix |
|---|---|---|
| `GITechDemo::OnUpdate()` | the sun's direction gets its vertical component only while the light animation runs, so a direction set by hand, through the X and Z parameters, is wrong until the animation has run | set it on every update |
| `MotionBlur.hlsl` | divides by the duration of the frame, which is zero on the first one, so that frame's blur samples at NaN offsets | skip the blur in `MotionBlurPass` while `Time::GetRealDeltaTime()` is zero |
| `GITechDemo::OnUpdate()` | a disabled block records a camera and light position at which rendering produces NaNs. Not investigated | |
| `AppResources.cpp` | loads `shaders/SkyBox.hlsl`, but the file is `Skybox.hlsl`. Works only because Windows ignores case | correct the path |
