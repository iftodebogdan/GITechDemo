# Known issues

Defects waiting to be fixed. **Delete an entry when you fix it**, and add the ones you find. Suggested fixes are untried.

The [framework](https://github.com/iftodebogdan/SynesthesiaFramework/blob/main/docs/KNOWN_ISSUES.md) and the [graphics layer](https://github.com/iftodebogdan/Synesthesia3D/blob/main/docs/KNOWN_ISSUES.md) have their own lists.

| Where | Problem | Suggested fix |
|---|---|---|
| `DirectionalLightVolume.hlsl` | weights each sample by its distance along the ray instead of the length of its step, so the brightness of volumetric light depends on the number of samples and their distribution | weight by the step length, then adjust the intensities |
| `DirectionalLightVolumePass::Update()` | sets the texel size in `NearestDepthUpscaleParams.DstTexSize.zw` to 0, so the depth-aware upscale of volumetric light picks its four samples around the wrong point, which shows at edges | 1 / width and 1 / height, then new reference images |
