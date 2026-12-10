#include "Particles/ParticleSimulation.h"

#include "Application/Services/IJobSystem.h"
#include "Core/Maths/Maths.h"

namespace Opaax
{
    using enum EParticleChannel;

    namespace
    {
        /** What a particle has before the spawn modules, in EParticleChannel's order. */
        constexpr float BIRTH_VALUES[PARTICLE_CHANNEL_COUNT] = { 0.f, 0.f, 0.f, 0.f, 0.f, 1.f, 10.f, 0.f, 0.f,
                                                                 1.f, 1.f, 1.f, 1.f };

        /** Short of 1, so that adding up a lifetime's steps does not round it into one more. */
        constexpr float DEATH_AGE = 0.9999f;

        Uint8 ToByte(const float InValue) noexcept
        {
            return static_cast<Uint8>(Maths::Clamp(InValue, 0.f, 1.f) * 255.f + 0.5f);
        }
    }

    // =============================================================================
    // ParticleEmitterInstance
    // =============================================================================
    void ParticleEmitterInstance::Restart(const Uint64 InSeed)
    {
        m_Random.Seed(InSeed);
        m_Emitter.Reset();
        m_Instances.clear();
        m_Count       = 0;
        m_LoopTime    = 0.f;
        m_SpawnCarry  = 0.f;
        m_SpawnCount  = 0;
        m_bSpawnedAll = false;
    }

    void ParticleEmitterInstance::BeginStep(const TStrongObjectPtr<ParticleEmitter>& InEmitter, const ParticleStep& InStep,
                                            const bool bInSpawns)
    {
        if (!(m_Emitter == InEmitter))
        {
            m_Emitter         = InEmitter;
            m_bEmitterChanged = true;
        }
        m_Step = InStep;

        // An emitter that does not loop ends with its LoopTime at its Duration.
        const float lDuration = Maths::Max(m_Emitter->Duration, 0.01f);
        const auto  lEnded    = [this, lDuration] { return !m_Emitter->bLoop && m_LoopTime >= lDuration; };

        // A step that passes the loop's end is counted in pieces, each in the loop's own time.
        float lLeft = bInSpawns && m_Emitter->bEnabled ? InStep.Delta : 0.f;
        while (lLeft > 0.f && !lEnded())
        {
            if (m_LoopTime >= lDuration) { m_LoopTime = 0.f; }

            const float lTo = Maths::Min(m_LoopTime + lLeft, lDuration);
            for (const TStrongObjectPtr<ParticleEmitterModule>& lModule : m_Emitter->EmitterModules)
            {
                if (lModule->bEnabled)
                {
                    m_SpawnCarry += Maths::Max(lModule->CountSpawns(m_LoopTime, lTo, m_Random, InStep.Parameters), 0.f);
                }
            }

            lLeft      = lTo < lDuration ? 0.f : lLeft - (lTo - m_LoopTime);
            m_LoopTime = lTo;
        }

        m_SpawnCount  = static_cast<Uint32>(Maths::Min(m_SpawnCarry + 1e-3f, 1e6f));
        m_SpawnCarry  = Maths::Clamp(m_SpawnCarry - static_cast<float>(m_SpawnCount), 0.f, 1.f);
        m_bSpawnedAll = !bInSpawns || !m_Emitter->bEnabled || lEnded();
    }

    void ParticleEmitterInstance::Simulate(IJobSystem& InJobs)
    {
        if (!m_Emitter) { return; }

        AgeAndRemoveDead(InJobs);
        Spawn();

        m_Instances.resize(m_Count);
        const Uint32 lChunks = (m_Count + PARTICLE_CHUNK_SIZE - 1) / PARTICLE_CHUNK_SIZE;
        InJobs.ParallelFor(lChunks, [this](const Uint32 InChunk) { UpdateChunk(InChunk); });
    }

    void ParticleEmitterInstance::AgeAndRemoveDead(IJobSystem& InJobs)
    {
        float* const       lAge  = m_Channels[static_cast<Uint32>(Age)].data();
        const float* const lRate = m_Channels[static_cast<Uint32>(AgeRate)].data();
        for (Uint32 i = 0; i < m_Count; ++i) { lAge[i] += lRate[i] * m_Step.Delta; }

        Uint32 lFirstDead = 0;
        while (lFirstDead < m_Count && lAge[lFirstDead] < DEATH_AGE) { ++lFirstDead; }
        if (lFirstDead == m_Count) { return; }

        // The survivors after the first dead move down, in order, the same way in each channel.
        m_Survivors.clear();
        for (Uint32 i = lFirstDead + 1; i < m_Count; ++i)
        {
            if (lAge[i] < DEATH_AGE) { m_Survivors.emplace_back(i); }
        }

        const Uint32 lMoved = static_cast<Uint32>(m_Survivors.size());
        const Uint32 lGrain = lMoved > PARTICLE_CHUNK_SIZE ? 1u : PARTICLE_CHANNEL_COUNT;
        InJobs.ParallelFor(PARTICLE_CHANNEL_COUNT, [this, lFirstDead, lMoved](const Uint32 InChannel)
        {
            float* const lValues = m_Channels[InChannel].data();
            for (Uint32 i = 0; i < lMoved; ++i) { lValues[lFirstDead + i] = lValues[m_Survivors[i]]; }
        }, lGrain);

        m_Count = lFirstDead + lMoved;
    }

    void ParticleEmitterInstance::Spawn()
    {
        const Uint32 lRoom = m_Emitter->MaxParticles > m_Count ? m_Emitter->MaxParticles - m_Count : 0u;
        const Uint32 lBorn = Maths::Min(m_SpawnCount, lRoom);

        ParticleSpawnSpan lSpan;
        lSpan.Count = lBorn;
        for (Uint32 lChannel = 0; lChannel < PARTICLE_CHANNEL_COUNT; ++lChannel)
        {
            TDynArray<float>& lValues = m_Channels[lChannel];
            lValues.resize(m_Count);
            lValues.resize(m_Count + lBorn, BIRTH_VALUES[lChannel]);
            lSpan.Channels[lChannel] = lValues.data() + m_Count;
        }
        m_Count += lBorn;
        if (lBorn == 0) { return; }

        for (const TStrongObjectPtr<ParticleSpawnModule>& lModule : m_Emitter->SpawnModules)
        {
            if (lModule->bEnabled) { lModule->Spawn(lSpan, m_Random, m_Step.Parameters); }
        }

        // Turned with the emitter, and placed where it was when each was born: the births are spread over
        // the step, so a fast emitter leaves a line, not clumps. The step's move is made whole after this,
        // so each starts back by the part of it before its birth.
        const float lCos = Maths::Cos(m_Step.Rotation);
        const float lSin = Maths::Sin(m_Step.Rotation);
        for (Uint32 i = 0; i < lBorn; ++i)
        {
            const float lBirth = static_cast<float>(i + 1) / static_cast<float>(lBorn + 1);

            const Vector2F lOffset{ lSpan[X][i], lSpan[Y][i] };
            const Vector2F lVelocity{ lSpan[VelocityX][i], lSpan[VelocityY][i] };
            const Vector2F lTurned{ lCos * lVelocity.x - lSin * lVelocity.y, lSin * lVelocity.x + lCos * lVelocity.y };

            const Vector2F lFrom = m_Emitter->bLocalSpace
                                       ? Vector2F{ 0.f, 0.f }
                                       : m_Step.PreviousOrigin + (m_Step.Origin - m_Step.PreviousOrigin) * lBirth;

            lSpan[X][i]         = lFrom.x + lCos * lOffset.x - lSin * lOffset.y - lTurned.x * lBirth * m_Step.Delta;
            lSpan[Y][i]         = lFrom.y + lSin * lOffset.x + lCos * lOffset.y - lTurned.y * lBirth * m_Step.Delta;
            lSpan[VelocityX][i] = lTurned.x;
            lSpan[VelocityY][i] = lTurned.y;
            lSpan[Rotation][i] += m_Step.Rotation;
        }
    }

    void ParticleEmitterInstance::UpdateChunk(const Uint32 InChunk)
    {
        const Uint32 lFirst = InChunk * PARTICLE_CHUNK_SIZE;
        const Uint32 lCount = Maths::Min(PARTICLE_CHUNK_SIZE, m_Count - lFirst);

        // What only this step's picture needs lives on the stack.
        float lDrawn[6][PARTICLE_CHUNK_SIZE];
        for (Uint32 lRow = 0; lRow < 5; ++lRow)
        {
            for (Uint32 i = 0; i < lCount; ++i) { lDrawn[lRow][i] = 1.f; }
        }
        for (Uint32 i = 0; i < lCount; ++i) { lDrawn[5][i] = static_cast<float>(m_Emitter->Frame); }

        ParticleChunk lChunk;
        lChunk.Count = lCount;
        for (Uint32 lChannel = 0; lChannel < PARTICLE_CHANNEL_COUNT; ++lChannel)
        {
            lChunk.Channels[lChannel] = m_Channels[lChannel].data() + lFirst;
        }
        lChunk.Scale = lDrawn[0];
        for (Uint32 lTint = 0; lTint < 4; ++lTint) { lChunk.Tint[lTint] = lDrawn[1 + lTint]; }
        lChunk.Frame      = lDrawn[5];
        lChunk.FrameCount = Maths::Max(static_cast<Uint32>(m_Frames.size()), 1u);

        for (const TStrongObjectPtr<ParticleUpdateModule>& lModule : m_Emitter->UpdateModules)
        {
            if (lModule->bEnabled) { lModule->Update(lChunk, m_Step); }
        }

        const float lDelta = m_Step.Delta;
        const auto  lMove  = [&lChunk, lDelta](const EParticleChannel InValue, const EParticleChannel InSpeed)
        {
            float* const       lValue = lChunk[InValue];
            const float* const lSpeed = lChunk[InSpeed];
            for (Uint32 i = 0; i < lChunk.Count; ++i) { lValue[i] += lSpeed[i] * lDelta; }
        };
        lMove(X, VelocityX);
        lMove(Y, VelocityY);
        lMove(Rotation, Spin);

        // Local particles are drawn around the emitter, and move with it between two steps.
        Vector2F lOrigin{ 0.f, 0.f };
        Vector2F lCarried{ 0.f, 0.f };
        if (m_Emitter->bLocalSpace)
        {
            lOrigin  = m_Step.Origin;
            lCarried = lDelta > 0.f ? (m_Step.Origin - m_Step.PreviousOrigin) * (1.f / lDelta) : lCarried;
        }

        QuadInstance* const lOut = m_Instances.data() + lFirst;
        for (Uint32 i = 0; i < lCount; ++i)
        {
            QuadInstance& lQuad = lOut[i];
            lQuad.Position = { lChunk[X][i] + lOrigin.x, lChunk[Y][i] + lOrigin.y };
            lQuad.Size     = lChunk[Size][i] * lChunk.Scale[i];
            lQuad.Rotation = lChunk[Rotation][i];
            lQuad.Velocity = { lChunk[VelocityX][i] + lCarried.x, lChunk[VelocityY][i] + lCarried.y };
            lQuad.Spin     = lChunk[Spin][i];
            lQuad.Color[0] = ToByte(lChunk[Red][i] * lChunk.Tint[0][i]);
            lQuad.Color[1] = ToByte(lChunk[Green][i] * lChunk.Tint[1][i]);
            lQuad.Color[2] = ToByte(lChunk[Blue][i] * lChunk.Tint[2][i]);
            lQuad.Color[3] = ToByte(lChunk[Alpha][i] * lChunk.Tint[3][i]);
        }

        if (m_Frames.empty())
        {
            for (Uint32 i = 0; i < lCount; ++i)
            {
                lOut[i].UV[0] = lOut[i].UV[1] = 0;
                lOut[i].UV[2] = lOut[i].UV[3] = 65535;
            }
            return;
        }

        for (Uint32 i = 0; i < lCount; ++i)
        {
            const Uint32 lFrame = static_cast<Uint32>(Maths::Max(lChunk.Frame[i], 0.f)) % lChunk.FrameCount;
            for (Uint32 lSide = 0; lSide < 4; ++lSide) { lOut[i].UV[lSide] = m_Frames[lFrame][lSide]; }
        }
    }

    // =============================================================================
    // ParticleSystemInstance
    // =============================================================================
    void ParticleSystemInstance::Restart(const Uint64 InSeed)
    {
        m_Seed     = InSeed;
        m_bStarted = false;
        m_bStopped = false;
        m_Parameters.Clear();
        for (Uint64 i = 0; i < m_Emitters.size(); ++i) { m_Emitters[i].Restart(EmitterSeed(i)); }
    }

    void ParticleSystemInstance::BeginStep(const ParticleSystem& InSystem, const float InDelta, const Vector2F& InOrigin,
                                           const float InRotation)
    {
        ParticleStep lStep;
        lStep.Delta          = InDelta;
        lStep.Origin         = InOrigin;
        lStep.PreviousOrigin = m_bStarted ? m_Origin : InOrigin;
        lStep.Rotation       = InRotation;
        for (const ParticleParameter& lParameter : InSystem.Parameters) { lStep.Parameters.Set(lParameter.Name, lParameter.Default); }
        for (const auto& [lName, lValue] : m_Parameters.GetAll())       { lStep.Parameters.Set(lName, lValue); }

        m_Origin   = InOrigin;
        m_bStarted = true;

        // An emitter added while it plays starts now; a removed one goes with its particles.
        while (m_Emitters.size() > InSystem.Emitters.size()) { m_Emitters.pop_back(); }
        while (m_Emitters.size() < InSystem.Emitters.size())
        {
            m_Emitters.emplace_back(EmitterSeed(m_Emitters.size()));
        }

        for (Uint64 i = 0; i < m_Emitters.size(); ++i)
        {
            m_Emitters[i].BeginStep(InSystem.Emitters[i], lStep, !m_bStopped);
        }
    }

    void ParticleSystemInstance::Simulate(IJobSystem& InJobs)
    {
        InJobs.ParallelFor(static_cast<Uint32>(m_Emitters.size()),
                           [this, &InJobs](const Uint32 InEmitter) { m_Emitters[InEmitter].Simulate(InJobs); });
    }

    bool ParticleSystemInstance::IsFinished() const noexcept
    {
        for (const ParticleEmitterInstance& lEmitter : m_Emitters)
        {
            if (!lEmitter.IsFinished()) { return false; }
        }
        return m_bStarted;
    }

    Uint32 ParticleSystemInstance::GetCount() const noexcept
    {
        Uint32 lCount = 0;
        for (const ParticleEmitterInstance& lEmitter : m_Emitters) { lCount += lEmitter.GetCount(); }
        return lCount;
    }
}
