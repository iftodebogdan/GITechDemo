# Known issues

Defects waiting to be fixed. **Delete an entry when you fix it**, and add the ones you find. Suggested fixes are untried.

The [framework](../framework/docs/KNOWN_ISSUES.md) and the [engine](../framework/external/Synesthesia3D/docs/KNOWN_ISSUES.md) have their own lists.

| Where | Problem | Suggested fix |
|---|---|---|
| `GITechDemo::OnUpdate()` | the sun's direction gets its vertical component only while the light animation runs, so a direction set by hand, through the X and Z parameters, is wrong until the animation has run | set it on every update |
| `MotionBlur.hlsl` | divides by the duration of the frame, which is zero on the first one, so that frame's blur samples at NaN offsets | skip the blur in `MotionBlurPass` while `Time::GetRealDeltaTime()` is zero |
| `MotionBlur.hlsl` | adds a velocity in clip space, where Y points up, to texture coordinates, where it points down, so vertical blur goes the wrong way. Found by reading the code | multiply the velocity by `float2(0.5f, -0.5f)`, then adjust the intensity |
| `DirectionalLightVolume.hlsl` | weights each sample by its distance along the ray instead of the length of its step, so the brightness of volumetric light depends on the number of samples and their distribution | weight by the step length, then adjust the intensities |
| `GITechDemo::OnUpdate()` | a disabled block records a camera and light position at which rendering produces NaNs. Not investigated | |
| Startup | prints `*** pivot = 0 in mat_inv. ***`: a matrix that cannot be inverted. Seen in a Release build started without focus. Not investigated | |
| `HDRToneMappingPass` | a Release build crashes at startup if the color correction texture is missing, even with color correction off. Other textures not tested | use the texture only if it was loaded |
| `AppResources.cpp` | loads `shaders/SkyBox.hlsl`, but the file is `Skybox.hlsl`. Works only because Windows ignores case | correct the path |
