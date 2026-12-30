## GITechDemo [![Build status](https://github.com/iftodebogdan/GITechDemo/actions/workflows/build.yml/badge.svg?branch=main)](https://github.com/iftodebogdan/GITechDemo/actions/workflows/build.yml)
###### Global illumination technical demo

![GITechDemo v1.6.1 screenshot](https://cloud.githubusercontent.com/assets/3004291/15302439/a855f494-1bbb-11e6-85fa-7af9e1429357.png)

GITechDemo is a global illumination technical demo application developed using a custom graphics layer and incorporates the following rendering techniques:
- Physically based rendering pipeline implementation
- High-dynamic-range rendering
- Deferred shading
- Cook-Torrance, Blinn-Phong, Ashikhmin-Shirley and Ward BRDFs
- Cascaded shadow maps
- Percentage-closer filtering for soft shadows
- Ray marched volumetric lighting
- Reflective shadow maps for indirect illumination
- Screen space ambient occlusion
- Screen space reflections
- Depth of field with bokeh
- Camera motion blur
- Bloom
- Anamorphic lens flares
- Filmic tone-mapping
- Fast approximate anti-aliasing (FXAA)
- Film grain

Its purpose is to provide a testbed for accelerating the research, development and assessment of various rendering techniques for educational purposes or as proof of concept. It also serves as a showcase for the underlying graphics layer, [Synesthesia3D](https://github.com/iftodebogdan/Synesthesia3D), and aids in its continued development by exposing missing features or various bugs.

### Getting started
###### Hardware requirements
You will need a PC running Windows 10 or newer, with the latest drivers for its video card installed. GITechDemo uses Direct3D 12 if the card supports it with Shader Model 6.0, otherwise Direct3D 11 or Direct3D 9. It also runs on Vulkan 1.3, see [Command line options](#command-line-options).

###### Software requirements
You will need Visual Studio 2026 in order to compile the code. You can [grab the free Community Edition](https://www.visualstudio.com/) from their official website. What Direct3D 9 needs for compilation is included in the repository of Synesthesia3D, and what the other graphics APIs need is part of Visual Studio or downloaded automatically.

To run the application with Direct3D 9, you will also need the [DirectX End-User Runtimes (June 2010)](https://www.microsoft.com/en-us/download/confirmation.aspx?id=8109).

###### Compiling from source code guide
The application framework and the graphics layer are git submodules, so clone the repository together with them:

```
git clone --recursive --filter=blob:none https://github.com/iftodebogdan/GITechDemo.git
```

The filter leaves out the files of older versions until you need them. Without it, the download is about three times as large.

Then double-click "setup.bat". It writes the solution with [Sharpmake](https://github.com/ubisoft/Sharpmake). It also fetches the submodules, should your clone lack them, and sets two git options that keep them in step.

The first time on a PC, this takes about 10 minutes and needs an internet connection: [vcpkg](https://github.com/microsoft/vcpkg) downloads the source code of the external libraries and builds them. They need up to 4 GB, and you can choose where to keep them. Other clones use the same folder and are ready in about a minute. To choose another place later, delete "%LOCALAPPDATA%\vcpkg" and run "generate.bat".

Open "GITechDemo.sln", choose a configuration ('Debug', 'Profile' or 'Release') and press F5. Alternatively, build it from a Developer Command Prompt:

```
msbuild GITechDemo.sln -m -p:Configuration=Release
```

The first build takes longer, because it also compiles all the models and textures. The executable ends up in "build\bin\\<configuration>". When starting it outside of Visual Studio, set the working directory to "build\run".

After adding, moving or deleting files, run "generate.bat" to update the projects.

If you've encountered any problems along the way, be sure to [create an issue](https://github.com/iftodebogdan/GITechDemo/issues).

###### Controls
Move with W, A, S and D, hold the left mouse button to look around and the right one to roll. Left Shift speeds the camera up and left Ctrl slows it down. The menu at the top of the window opens the rendering parameters, the profiler and the texture viewer.

###### Command line options
- "-api \<name>" uses this graphics API: "d3d12", "d3d11", "vulkan" or "d3d9".
- "-renderdoc" loads [RenderDoc](https://renderdoc.org), if it is installed, so that you can attach it later to capture a frame.
- "-pix" does the same for [PIX](https://devblogs.microsoft.com/pix/), which only supports Direct3D 12.
- "-gpuvalidation" turns on GPU-based validation in Debug builds. This finds more mistakes, but takes up to half a minute before the first picture.

In Visual Studio, enter them in the properties of the project "GITechDemo", under "Debugging", "Command Arguments".

###### Release builds
As an alternative to creating your own binaries from the latest code base, you could also [check out some of the already existing release builds](https://github.com/iftodebogdan/GITechDemo/releases) which include x86 and x64 executables in both Release and Profile configurations, with the latter having profile markers inserted at key points in the rendering pipeline. These will aid profiling tools, such as [PIX for Windows](https://en.wikipedia.org/wiki/PIX_(Microsoft)) or [Intel GPA](https://software.intel.com/en-us/gpa), in organizing captured draw calls. Make sure you have installed the Microsoft Visual C++ Redistributable for Visual Studio 2022 for [x86](https://aka.ms/vs/17/release/vc_redist.x86.exe) and/or [x64](https://aka.ms/vs/17/release/vc_redist.x64.exe) systems and the [DirectX End-User Runtimes (June 2010)](https://www.microsoft.com/en-us/download/confirmation.aspx?id=8109) before attempting to launch the application.

### Documentation
- [Architecture](docs/ARCHITECTURE.md): how the application is put together and how to extend it
- [SynesthesiaFramework](https://github.com/iftodebogdan/SynesthesiaFramework): the reusable part, for starting an application of your own
- [Synesthesia3D](https://github.com/iftodebogdan/Synesthesia3D): the graphics layer over Direct3D 12, Direct3D 11, Vulkan and Direct3D 9
- [Known issues](docs/KNOWN_ISSUES.md)
- [AI work journal](docs/ai/journal/README.md)

### License
Copyright (C) Iftode Bogdan-Marius

GITechDemo is licensed under the [GNU General Public License, version 3](LICENSE) or later, and so are the framework and the graphics layer. Third party libraries, in their repositories or downloaded by vcpkg, are covered by their own licenses.
