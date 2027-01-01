using System.Collections.Generic;
using System.IO;
using Sharpmake;

[module: Sharpmake.Include(@"framework\sharpmake\SynesthesiaFramework.sharpmake.cs")]
[module: Sharpmake.Include(@"framework\graphics\sharpmake\Synesthesia3DTools.sharpmake.cs")]

namespace Synesthesia
{
    [Sharpmake.Generate]
    public class GITechDemo : Application
    {
        public GITechDemo() : base("GITechDemo")
        {
        }

        public override void ConfigureAll(Configuration conf, Target target)
        {
            base.ConfigureAll(conf, target);
            OptimizeWholeProgram(conf, target);
            AddPrecompiledHeader(conf);
            conf.IncludePrivatePaths.Add(@"[project.SourceRootPath]\render");
            conf.IncludePrivatePaths.Add(@"[project.SourceRootPath]\resources");

            conf.AddPrivateDependency<ImageComparer>(Target.For(Optimization.Release), DependencySetting.OnlyBuildOrder);

            // Most builds on GitHub leave out the assets
            if (Directory.Exists(GITechDemoAssets.Folder))
                conf.AddPrivateDependency<GITechDemoAssets>(Target.For(Optimization.Release), DependencySetting.OnlyBuildOrder);
        }
    }

    [Sharpmake.Generate]
    public class GITechDemoAssets : AssetProject
    {
        public static readonly string Folder = Path.Combine(Folders.Root, "assets");

        public GITechDemoAssets() : base("GITechDemo_Assets", Folder)
        {
        }

        public override void ConfigureAll(Configuration conf, Target target)
        {
            base.ConfigureAll(conf, target);
            conf.SolutionFolder = "App";

            CompileModel(conf, @"models\pbr-test\sphere.obj");
            CompileModel(conf, @"models\sponza\sponza.obj").AdditionalInputs.Add(Path.Combine(Folder, @"models\sponza\sponza.mtl"));

            CompileMaterialTextures(conf, @"models\pbr-test\textures");
            CompileMaterialTextures(conf, @"models\sponza\textures");

            CompileTexture(conf, @"textures\ascii_map.dds", "L8", 1);
            CompileTexture(conf, @"textures\bayer_matrix.dds", "L8", 1);
            CompileTexture(conf, @"textures\ContrastEnhance.dds", "A8R8G8B8", 1);
            CompileTexture(conf, @"textures\envmap.dds", "A8R8G8B8");
            CompileTexture(conf, @"textures\irradiance.dds", "A8R8G8B8");
            CompileTexture(conf, @"textures\LensFlareDirt.png", "A8R8G8B8");
            CompileTexture(conf, @"textures\LensFlareGhostColorLUT.png", "A8R8G8B8");
            CompileTexture(conf, @"textures\LensFlareStarBurst.png", "A8R8G8B8");
            CompileTexture(conf, @"textures\noise.dds", "L8", 1);
            CompileTexture(conf, @"textures\sky.dds", "A16B16G16R16F");
        }

        private void CompileMaterialTextures(Configuration conf, string folder)
        {
            foreach (string file in Directory.GetFiles(Path.Combine(Folder, folder), "*.tga", SearchOption.AllDirectories))
            {
                string name = Path.GetFileNameWithoutExtension(file).ToLowerInvariant();
                bool isGrayscale = name.EndsWith("metallic") || name.EndsWith("roughness");
                CompileTexture(conf, Path.GetRelativePath(Folder, file), isGrayscale ? "L8" : "A8R8G8B8");
            }
        }
    }

    [Sharpmake.Generate]
    public class GITechDemoSolution : CommonSolution
    {
        public GITechDemoSolution() : base("GITechDemo")
        {
        }

        [Configure]
        public void ConfigureAll(Configuration conf, Target target)
        {
            conf.AddProject<GITechDemo>(target);
            conf.SetStartupProject<GITechDemo>();
        }

        [Sharpmake.Main]
        public static void SharpmakeMain(Arguments arguments)
        {
            Folders.Root = Folders.OfThisScript();
            arguments.Generate<GITechDemoSolution>();
        }
    }
}
