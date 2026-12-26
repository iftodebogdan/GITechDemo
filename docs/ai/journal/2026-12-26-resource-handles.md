# Typed resource handles

- **Date:** 2026-12-24 to 2026-12-26
- **Agent:** Claude

## Request
Resources were addressed by plain slot numbers. A number that outlived its resource silently reached whatever took over the slot, a double release corrupted the free list, and any number could be passed to any function. Make that impossible, and make it clear who releases what.

## Changes
- `Handle<T>` replaces the slot numbers in the public API. `ResourcePool` replaces the resource lists and free lists of `ResourceManager`.
- `Release*()` resets the handle it is given. A double release asserts in Debug and does nothing in Release.
- An unset sampler means no texture. It used to mean texture 0.
- A render target releases its own textures. Before, every recreated render target leaked them.
- Vertex buffers are now released before their format and index buffer.
- Fixed a dangling shadow copy pointer in ratio-sized render target textures.

How it works now is in [ARCHITECTURE.md](../../ARCHITECTURE.md), section 5.

## Decisions
- **One owner per resource and no reference counts.** The approach follows HypeHype's renderer (Aaltonen, SIGGRAPH 2023). Only the owner may keep a raw pointer next to its handle.
- **Resources stay separate heap objects**, unlike in HypeHype, because each backend has its own subclasses. Pointers therefore stay valid when a pool grows.
- **32 bits, half for the generation.** 64-bit handles were considered, but a sampler has only 4 bytes in the shader input buffer. A slot that runs out of generations is retired instead of starting over.
- **`Get*` does not assert on a stale handle**, so that it can be used to ask whether a resource still exists.
- **Four raw pointers remain inside the engine**: two in `VertexBuffer`, one each in `ShaderInput` and `ShaderProgram`. The release order protects them. The vertex format is read for every vertex written, so a lookup there would be slow.
- **The pools are hidden from the public headers**, because clients cannot use them and would have to include `<mutex>` for them.
- **Sharing textures between models was left out.** Sampler settings live on the texture, so it first needs several textures on the same memory.

## Verification
- Engine, client and tools: all configurations on x86 and x64 build without warnings.
- A throwaway test on the null renderer: stale and empty handles, double release, slot reuse and retirement, a full pool, rebinding a render target that has a shadow copy, and 8 threads creating and releasing at once.
- The client renders the same images as before, also after freeing and reloading a model, a material, a shader and a texture while running.
- Changing the resolution repeatedly: the number of live textures used to grow by 2 each time and now stays constant.
- `ModelCompiler` and `TextureCompiler` output is byte-identical to before.
- Not tested: a lost device, and running out of slots in the client.

## Open items
- A handle that outlives the renderer can look valid in the next renderer instance, because its pools count from the start again. Reset handles when the renderer is destroyed.
- `ThreadSafeList.h` is no longer used by the engine, only by clients.
