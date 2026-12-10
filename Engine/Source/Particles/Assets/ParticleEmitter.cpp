#include "Particles/Assets/ParticleEmitter.h"

#include "Particles/Modules/EmitterModules.h"
#include "Particles/Modules/SpawnModules.h"
#include "Particles/Modules/UpdateModules.h"

namespace Opaax
{
    ParticleEmitter::ParticleEmitter()
    {
        EmitterModules.emplace_back(NewObject<SpawnRateModule>());
        SpawnModules.emplace_back(NewObject<InitializeParticleModule>());
        SpawnModules.emplace_back(NewObject<AddVelocityModule>());
        UpdateModules.emplace_back(NewObject<ColorOverLifeModule>());
    }
}
