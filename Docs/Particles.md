# Particles

Dust, sparks, smoke, fire: many small quads that are born, move and fade. An effect is a **Particle
System** asset, built like Unreal's: a system holds emitters, an emitter holds stacks of modules.

## Make one

1. In the Resource Browser, right-click a folder > **New Asset** > **Rendering** > **Particle System**. It
   starts with an emitter that already shows something.
2. Put a **ParticleSystem** component on an entity and drop the asset on its `System`. It plays in the
   viewport, and in the game from the entity's start (`bPlayOnStart`).

Double-click the asset to edit it. Its window plays the effect above its stack of modules, which scrolls on
its own; an effect that ends plays again. Edits show at once, saved or not: in the window, in the viewport and
in a game played in the editor. **Restart** plays it from its start, **View height** zooms, and each parameter
has a slider to try values with (they are not saved).

Curves and gradients are edited on their picture, from birth (left) to death (right): drag a key, double-click
to add one, right-click to remove it. The selected key's values are below.

An emitter's modules run from top to bottom:

| Stack | Says | Modules |
|---|---|---|
| `EmitterModules` | how many are born, and when | `SpawnRateModule`, `SpawnBurstModule` |
| `SpawnModules` | what each starts with | `InitializeParticleModule` (lifetime, size, rotation, colour), `SpawnShapeModule`, `AddVelocityModule` |
| `UpdateModules` | what happens to it each step | `GravityModule`, `DragModule`, `SizeOverLifeModule`, `ColorOverLifeModule`, `SheetAnimationModule` |

Below them, how it is drawn: a texture, a sheet or neither (plain squares), a material (lights, normal map,
a shader of the game's, as for sprites), `Blend` (`Alpha` covers what is behind, `Glow` adds light to it),
a layer and an order. **At the same layer and order, particles are drawn over sprites**: give a lower
`OrderInLayer` to put them behind.

`MaxParticles` caps an emitter: births past it are dropped. `bLocalSpace` makes particles follow the
emitter instead of staying where they were born.

## From code

```cpp
// A property: Opaax::TAssetRef<Opaax::ParticleSystem> Dust;
const Uint32 lDust = SpawnParticles(Dust, GetTransform().Position);
GetSubsystem<ParticleSubsystem>()->SetParameter(lDust, OPAAX_ID("Impact"), lSpeed / 500.f);
```

The effect plays until it ends by itself; `ParticleSubsystem::Stop(id)` ends its births, and the living
particles finish. `Play(entity)` starts a component's effect again.

**Parameters** are numbers the system lists with a default. A module's value that names one (its
`Parameter` field) is multiplied by it: a burst's `Amount` naming `Impact` gives twice the dust at 2.

## A module of your own

A class and a registration line, in the engine or a game; the editor's Add menu then offers it:

```cpp
class WindModule final : public Opaax::ParticleUpdateModule
{
    OPAAX_OBJECT(WindModule, Opaax::ParticleUpdateModule)

public:
    float Strength = 100.f;
    OPAAX_PROPERTIES(WindModule, OPAAX_PROP(Strength))

    void Update(Opaax::ParticleChunk& InOutChunk, const Opaax::ParticleStep& InStep) const override
    {
        float* lVelocityX = InOutChunk[Opaax::EParticleChannel::VelocityX];
        for (Opaax::Uint32 i = 0; i < InOutChunk.Count; ++i) { lVelocityX[i] += Strength * InStep.Delta; }
    }
};
OPAAX_REGISTER_OBJECT(WindModule);
```

It gets up to 2,048 particles at a time, each attribute as an array of floats. Spawn and update modules run
on worker threads, several at once: keep no state in the module, and touch nothing but what it is given
(never the world).

## How it runs

- **Steps.** Effects advance in the world's fixed steps, so they are the same at any frame rate and hold
  still when it is paused. Between two steps, the shader draws each particle back along its velocity.
- **Threads.** From 4,096 particles alive, a step starts on the job system and is finished when the world
  is drawn, the main thread taking the chunks left. Below, it runs at once. A seed gives the same
  particles either way.
- **Drawing.** Each emitter is one instanced draw call (`Renderer2D::DrawInstances`), 40 bytes a particle.
- **Editing.** An edit replaces the emitters, never changes them, so jobs read the old ones safely; effects
  under way go on with the new values.

In a script, `particles.spawn` plays an effect and `particles.info` tells what is alive
([Automation.md](Automation.md)). Judge speed in a release build: the simulation counts on the compiler's
vectorisation, and a debug one is many times slower.
