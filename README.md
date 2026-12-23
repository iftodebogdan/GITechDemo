## Synesthesia3D
###### Direct3D 9 rendering engine

![GITechDemo, a global illumination demo built on Synesthesia3D](https://cloud.githubusercontent.com/assets/3004291/15302439/a855f494-1bbb-11e6-85fa-7af9e1429357.png)
*GITechDemo, a global illumination technical demo built on Synesthesia3D*

Synesthesia3D is a custom rendering engine written in C++ and built as a DLL on top of Direct3D 9 (Shader Model 3.0). It provides:
- Textures (1D, 2D, 3D and cube maps), render targets (including multiple render targets), vertex and index buffers
- HLSL shaders compiled at run time, with shader constants set by name
- Render and sampler state management which filters out redundant state changes
- Device loss and resolution change handling
- Resource loading from multiple threads
- Profiling markers with GPU timings
- Compact binary texture and model formats, with command line tools to create them
- Experimental support for Microsoft's D3D9On12 mapping layer

It is deliberately a thin layer: scene management, cameras, materials and rendering techniques are left to the application. Its showcase is GITechDemo, which serves as a testbed for rendering techniques and aids in the continued development of the engine by exposing missing features or various bugs.

### Getting started
###### Hardware requirements
You will need a PC running Windows 10 or newer and equipped with a DirectX 9.0c compliant video card (i.e. with support for Shader Model 3.0), with the latest drivers installed.

###### Software requirements
You will need Visual Studio 2022 (or a newer version with the v143 platform toolset installed) in order to compile the code. You can [grab the free Community Edition](https://www.visualstudio.com/) from their official website. If you do end up using another toolset, make sure that all projects that link against Synesthesia3D are built with the same platform toolset as the latter, because of the presence of some STL objects on the DLL boundary (will be resolved at a later time).

The DirectX headers and libraries needed for compilation are included in the repository. To run anything built on the engine, you will need the [DirectX End-User Runtimes (June 2010)](https://www.microsoft.com/en-us/download/confirmation.aspx?id=8109). The third party libraries used by the asset tools additionally need the [Visual C++ 2005 and 2013 redistributables](https://learn.microsoft.com/en-us/cpp/windows/latest-supported-vc-redist) for the platform you are running.

###### Compiling from source code guide
Open "Synesthesia3DTools.sln", choose a configuration ('Debug' or 'Release') and a platform ('Windows_x86' or 'Windows_x64') and build the solution. Alternatively, from a Developer Command Prompt:

```
msbuild Synesthesia3DTools.sln -m -p:Configuration=Release -p:Platform=Windows_x64
```

This builds the engine and the asset tools into "build\msvc\bin\\<platform>\\<configuration>". The engine project also has a 'Profile' configuration, meant for use from your own solution. It and 'Debug' have profiling markers enabled, which aid tools such as [PIX for Windows](https://devblogs.microsoft.com/pix/) or [Intel GPA](https://www.intel.com/content/www/us/en/developer/tools/graphics-performance-analyzers/overview.html) in organizing captured draw calls.

###### Using the engine in your project
1. Add this repository to yours, for example as a git submodule.
2. Add "Synesthesia3D_win.vcxproj" to your solution and reference it from your project.
3. Import "Synesthesia3D.props" in your project and add `$(S3DPublicIncludeDirs)` to its include directories.

Public headers are then included as `<Synesthesia3D/Renderer.h>` and so on, and the engine DLL is copied next to your executable when it is built.

###### Asset tools
`ModelCompiler` converts 3D models to the engine's `.s3dmdl` format and `TextureCompiler` converts images to `.s3dtex`. Run either of them without arguments to see their options.

### Documentation
- [Architecture](docs/ARCHITECTURE.md): how the engine is put together and how to use and extend it
- [Known issues](docs/KNOWN_ISSUES.md)
- [AI work journal](docs/ai/journal/README.md)

The API is documented in the headers; "docs\Synesthesia3D.doxyfile" can be used to generate it with [Doxygen](https://www.doxygen.nl/).

If you've encountered any problems, be sure to [create an issue](https://github.com/iftodebogdan/GITechDemo/issues).

### License
Copyright (C) Iftode Bogdan-Marius

Synesthesia3D is licensed under the [GNU General Public License, version 3](LICENSE) or later. Third party libraries in "external" and "tools\external" are covered by their own licenses.
