// The Particles module's types. Each registers itself; see Engine/Registries/AutoRegistration.h.
#include "Engine/Registries/AutoRegistration.h"
#include "Particles/Assets/ParticleSystem.h"
#include "Particles/Modules/EmitterModules.h"
#include "Particles/Modules/SpawnModules.h"
#include "Particles/Modules/UpdateModules.h"
#include "Particles/ParticleSubsystem.h"
#include "Particles/ParticleSystemComponent.h"

namespace Opaax
{
    // An effect on an entity, and the effects of a world (Edit worlds included).
    OPAAX_REGISTER_NAMED_COMPONENT(ParticleSystemComponent, "ParticleSystem");
    OPAAX_REGISTER_OBJECT(ParticleSubsystem);

    OPAAX_REGISTER_OBJECT(ParticleSystem);
    OPAAX_REGISTER_OBJECT(ParticleEmitter);

    OPAAX_REGISTER_OBJECT(SpawnRateModule);
    OPAAX_REGISTER_OBJECT(SpawnBurstModule);

    OPAAX_REGISTER_OBJECT(InitializeParticleModule);
    OPAAX_REGISTER_OBJECT(SpawnShapeModule);
    OPAAX_REGISTER_OBJECT(AddVelocityModule);

    OPAAX_REGISTER_OBJECT(GravityModule);
    OPAAX_REGISTER_OBJECT(DragModule);
    OPAAX_REGISTER_OBJECT(SizeOverLifeModule);
    OPAAX_REGISTER_OBJECT(ColorOverLifeModule);
    OPAAX_REGISTER_OBJECT(SheetAnimationModule);
}
