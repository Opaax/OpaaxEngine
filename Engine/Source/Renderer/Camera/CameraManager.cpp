#include "Renderer/Camera/CameraManager.h"

#include "Application/OpaaxApplication.h"
#include "Application/Services/IConfigSystem.h"
#include "Application/Services/IEngine.h"
#include "Renderer/Config/Config_Renderer.h"

#include "Core/Maths/Maths.h"
#include "Renderer/CameraView.h"

#include "World/World.h"
#include "World/WorldManager.h"
#include "Renderer/Camera/CameraComponent.h"
#include "Renderer/Camera/CameraDirector.h"
#include "Renderer/Camera/CameraInterpolation.h"
#include "Renderer/Camera/CameraInterpolationComponent.h"
#include "World/Components/TransformComponent.h"
#include "World/Entity/Entity.h"
#include "World/Entity/EntityHierarchy.h"
#include "World/Entity/EntityMeta.h"
#include "World/Entity/TransformInterpolation.h"

namespace Opaax
{
    bool CameraManager::Startup()
    {
        m_WorldManager = &OpaaxApplication::GetAppService<IEngine>().GetWorldManager();
        m_RendererConfig = &OpaaxApplication::GetAppService<IConfigSystem>().Get<Config_Renderer>();

        return true;
    }

    void CameraManager::Shutdown()
    {
        m_WorldManager = nullptr;
        m_RendererConfig = nullptr;
    }

    // =========================================================================
    // FindLiveCamera — the highest priority wins, the first found among equals.
    // =========================================================================
    CameraResolution CameraManager::FindLiveCamera(World& InWorld)
    {
        CameraResolution lResolution;
        Int32            lBestPriority = 0;

        // Priorities only: the pose is computed once, for the winner.
        InWorld.Each<TransformComponent, CameraComponent>(
            [&](EntityID InEntity, TransformComponent&, CameraComponent& InCamera)
            {
                ++lResolution.Count;

                if (lResolution.Count > 1 && InCamera.Priority == lBestPriority)
                {
                    ++lResolution.Tied;
                    return;
                }

                if (lResolution.Count == 1 || InCamera.Priority > lBestPriority)
                {
                    lResolution.Entity = InEntity;
                    lResolution.Tied   = 1;
                    lBestPriority      = InCamera.Priority;
                }
            });

        return lResolution;
    }

    // =========================================================================
    // Resolve — the director's frame, or the live camera's view; no camera gives the default view.
    // =========================================================================
    CameraResolution CameraManager::Resolve(World& InWorld, const TOptional<float> InAlpha)
    {
        if (const CameraDirector* lDirector = InWorld.GetSubsystems().GetSubsystem<CameraDirector>())
        {
            return lDirector->Frame(InAlpha);
        }

        CameraResolution lResolution = FindLiveCamera(InWorld);
        if (lResolution.Count == 0)
        {
            return lResolution;
        }

        lResolution.View       = ResolveCamera(Entity{ lResolution.Entity, &InWorld }, InAlpha);
        lResolution.Unmodified = lResolution.View;
        return lResolution;
    }

    // =========================================================================
    // ResolveCamera — the world transform: a camera parented to the player follows it. With an
    //   alpha, its pose and its size are blended between its last two steps. Its rotation rolls the
    //   view only when it asks (bRotateView).
    // =========================================================================
    CameraView CameraManager::ResolveCamera(Entity InCamera, const TOptional<float> InAlpha)
    {
        const CameraComponent* lCamera = InCamera.IsValid() ? InCamera.TryGet<CameraComponent>() : nullptr;
        if (lCamera == nullptr)
        {
            return CameraView{};
        }

        if (!InAlpha.has_value())
        {
            const TransformComponent lPose = EntityHierarchy::WorldTransform(InCamera);
            return CameraView{ lPose.Position, lCamera->OrthoSize, lCamera->bRotateView ? lPose.Rotation : 0.f };
        }

        const TransformComponent lPose = EntityHierarchy::DisplayTransform(InCamera, *InAlpha);
        return CameraView{ lPose.Position,
                           ResolveDisplayOrthoSize(lCamera->OrthoSize, InCamera.TryGet<CameraInterpolationComponent>(), *InAlpha),
                           lCamera->bRotateView ? lPose.Rotation : 0.f };
    }

    void CameraManager::RecordCameraSteps(World& InWorld)
    {
        // Gathered first: recording adds components while the cameras are walked.
        TDynArray<EntityID> lCameras;
        InWorld.Each<TransformComponent, CameraComponent>([&lCameras](const EntityID InEntity, TransformComponent&, CameraComponent&)
        {
            lCameras.push_back(InEntity);
        });

        for (const EntityID lCamera : lCameras)
        {
            TransformInterpolation::RecordSteps(Entity{ lCamera, &InWorld });
            CameraInterpolation::RecordSteps(Entity{ lCamera, &InWorld });
        }
    }

    void CameraManager::Cut(World& InWorld)
    {
        TDynArray<EntityID> lCameras;
        InWorld.Each<TransformComponent, CameraComponent>([&lCameras](const EntityID InEntity, TransformComponent&, CameraComponent&)
        {
            lCameras.push_back(InEntity);
        });

        for (const EntityID lCamera : lCameras)
        {
            CameraInterpolation::Cut(Entity{ lCamera, &InWorld });
        }

        if (CameraDirector* lDirector = InWorld.GetSubsystems().GetSubsystem<CameraDirector>())
        {
            lDirector->Cut();
        }
    }

    // =========================================================================
    // Update — after the world's update (this subsystem is added after WorldManager), before the
    //   fixed steps. Every camera is recorded, so one that takes the view over is framed between its
    //   steps from its first frame, as the bodies it frames are.
    // =========================================================================
    void CameraManager::Update(const double InDeltaTime)
    {
        m_FrameDelta = InDeltaTime;

        World* lWorld = (m_WorldManager != nullptr) ? m_WorldManager->GetActiveWorld() : nullptr;

        if (lWorld == nullptr || lWorld->GetMode() != EWorldMode::Play)
        {
            return;
        }

        RecordCameraSteps(*lWorld);
    }

    // =========================================================================
    // Render — before the renderer draws (it is added after this subsystem), after the fixed steps.
    //   Edit worlds are skipped: the editor's camera sets their view.
    // =========================================================================
    void CameraManager::Render(const double InAlpha)
    {
        World* lWorld = (m_WorldManager != nullptr) ? m_WorldManager->GetActiveWorld() : nullptr;

        if (lWorld == nullptr || lWorld->GetMode() != EWorldMode::Play)
        {
            return;
        }

        // Interpolation off: the camera is where it is, like the bodies.
        const bool lInterpolate = m_RendererConfig == nullptr || m_RendererConfig->GetData().bInterpolation;

        // A camera raised since the last step (in Update, by a tool) takes over from this frame.
        if (CameraDirector* lDirector = lWorld->GetSubsystems().GetSubsystem<CameraDirector>())
        {
            lDirector->Direct();
        }

        CameraResolution lResolution = lInterpolate ? Resolve(*lWorld, static_cast<float>(InAlpha)) : Resolve(*lWorld);

        // Nothing that is not a number reaches the renderer: the last good view of this world instead.
        if (m_GoodViewWorld != lWorld->GetHandle())
        {
            m_GoodViewWorld = lWorld->GetHandle();
            m_LastGoodView  = CameraView{};
        }

        const CameraView lAsResolved = lResolution.View;
        const EViewGuard lGuard      = GuardView(lResolution.View, m_LastGoodView);
        ReportGuard(*lWorld, lResolution.Entity, lGuard, lAsResolved);
        if (lGuard != EViewGuard::Replaced)
        {
            m_LastGoodView = lResolution.View;
        }

        // Always written, so removing the last camera resets to the default view.
        lWorld->SetCameraView(lResolution.View);

        ReportResolution(*lWorld, lResolution);

        // Blended, the world is drawn between its last step's start and its end; else at its end.
        CameraFrame lFrame;
        lFrame.World         = lWorld->GetHandle();
        lFrame.Resolution    = lResolution;
        lFrame.FrameDelta    = m_FrameDelta;
        lFrame.StepCount     = lWorld->GetStepCount();
        lFrame.Steps         = static_cast<Uint32>(lFrame.World == m_LastFrame.World
                                                       ? lFrame.StepCount - m_LastFrame.StepCount
                                                       : lFrame.StepCount);
        lFrame.Alpha         = lInterpolate ? InAlpha : 1.0;
        lFrame.bInterpolated = lInterpolate;
        lFrame.StepDelta     = lWorld->GetLastStepDelta();
        lFrame.GameTime      = lWorld->GetSteppedTime() - (1.0 - lFrame.Alpha) * lFrame.StepDelta;

        // A cut is this frame's: marked, then cleared on every camera.
        lWorld->Each<CameraComponent, CameraInterpolationComponent>(
            [&lFrame, &lResolution](const EntityID InEntity, CameraComponent&, CameraInterpolationComponent& InSizes)
            {
                lFrame.bCut  = lFrame.bCut || (InSizes.bCut && InEntity == lResolution.Entity);
                InSizes.bCut = false;
            });
        m_LastFrame = lFrame;

        if (m_Trace.has_value())
        {
            RecordTraceFrame(*lWorld, m_LastFrame);
        }
    }

    // =========================================================================
    // Trace
    // =========================================================================
    void CameraManager::StartTrace(const CameraTraceRecording& InSetup)
    {
        m_Trace = InSetup;
        m_Trace->Samples.clear();
        m_Trace->bTruncated   = false;
        m_Trace->World        = ObjectHandle();
        m_Trace->TargetEntity = ENTITY_NONE;

        OPAAX_LOG(LogCameraManager, Info, "Camera trace '{}' started (target '{}')", InSetup.Name.CStr(),
                  InSetup.Target.CStr());
    }

    bool CameraManager::StopTrace(CameraTraceRecording& OutTrace)
    {
        if (!m_Trace.has_value())
        {
            return false;
        }

        OutTrace = Move(*m_Trace);
        m_Trace.reset();

        // A trace of the same name is replaced.
        for (Uint64 lIndex = 0; lIndex < m_Traces.size(); ++lIndex)
        {
            if (m_Traces[lIndex].Name == OutTrace.Name)
            {
                m_Traces.erase(m_Traces.begin() + static_cast<Int64>(lIndex));
                break;
            }
        }
        if (m_Traces.size() >= MAX_KEPT_TRACES)
        {
            m_Traces.erase(m_Traces.begin());
        }
        m_Traces.push_back(OutTrace);

        OPAAX_LOG(LogCameraManager, Info, "Camera trace '{}' stopped: {} frame(s)", OutTrace.Name.CStr(),
                  OutTrace.Samples.size());
        return true;
    }

    const OpaaxString& CameraManager::GetTraceName() const noexcept
    {
        static const OpaaxString s_None;
        return m_Trace.has_value() ? m_Trace->Name : s_None;
    }

    const CameraTraceRecording* CameraManager::FindTrace(const OpaaxString& InName) const
    {
        for (const CameraTraceRecording& lTrace : m_Traces)
        {
            if (lTrace.Name == InName)
            {
                return &lTrace;
            }
        }
        return nullptr;
    }

    void CameraManager::RecordTraceFrame(World& InWorld, const CameraFrame& InFrame)
    {
        CameraTraceRecording& lTrace = *m_Trace;

        // A new world (a level opened): its target is found again.
        if (lTrace.World != InWorld.GetHandle())
        {
            lTrace.World        = InWorld.GetHandle();
            lTrace.TargetEntity = ENTITY_NONE;
        }

        if (lTrace.Samples.size() >= MAX_TRACE_FRAMES)
        {
            if (!lTrace.bTruncated)
            {
                lTrace.bTruncated = true;
                OPAAX_LOG(LogCameraManager, Warn, "Camera trace '{}' keeps its first {} frames: stop it sooner",
                          lTrace.Name.CStr(), MAX_TRACE_FRAMES);
            }
            return;
        }

        // The target, found by name once per world.
        Entity lTarget(lTrace.TargetEntity, &InWorld);
        if (!lTrace.Target.IsEmpty() && !lTarget.IsValid())
        {
            InWorld.Each<EntityMeta>([&](const EntityID InEntity, const EntityMeta& InMeta)
            {
                if (lTrace.TargetEntity == ENTITY_NONE && InMeta.Name == lTrace.Target)
                {
                    lTrace.TargetEntity = InEntity;
                }
            });
            lTarget = Entity(lTrace.TargetEntity, &InWorld);
        }

        lTrace.Samples.push_back(SampleFrame(InWorld, InFrame, lTarget));
    }

    CameraTraceSample CameraManager::SampleFrame(World& InWorld, const CameraFrame& InFrame, Entity InTarget)
    {
        CameraTraceSample lSample;
        lSample.FrameDelta   = InFrame.FrameDelta;
        lSample.Steps        = InFrame.Steps;
        lSample.Alpha        = InFrame.Alpha;
        lSample.StepDelta    = InFrame.StepDelta;
        lSample.GameTime     = InFrame.GameTime;
        lSample.bCut         = InFrame.bCut;
        lSample.ViewPosition = InFrame.Resolution.View.Position;
        lSample.ViewSize     = InFrame.Resolution.View.OrthoSize;
        lSample.ViewRotation = InFrame.Resolution.View.Rotation;

        if (InFrame.Resolution.Count > 0)
        {
            const EntityMeta* lMeta = Entity(InFrame.Resolution.Entity, &InWorld).TryGet<EntityMeta>();
            lSample.Camera = lMeta != nullptr ? lMeta->Name : OpaaxString("<unnamed>");
        }

        // The target where the renderer draws it.
        if (InTarget.IsValid() && InTarget.Has<TransformComponent>())
        {
            const TransformComponent lDrawn = InFrame.bInterpolated
                                                  ? EntityHierarchy::DisplayTransform(InTarget, static_cast<float>(InFrame.Alpha))
                                                  : EntityHierarchy::WorldTransform(InTarget);

            lSample.bHasTarget     = true;
            lSample.TargetPosition = lDrawn.Position;
        }

        return lSample;
    }

    EViewGuard CameraManager::GuardView(CameraView& InOutView, const CameraView& InLastGood) noexcept
    {
        if (!Maths::IsFinite(InOutView.Position.x) || !Maths::IsFinite(InOutView.Position.y)
            || !Maths::IsFinite(InOutView.OrthoSize) || !Maths::IsFinite(InOutView.Rotation))
        {
            InOutView = InLastGood;
            return EViewGuard::Replaced;
        }

        const float lSize = Maths::Clamp(InOutView.OrthoSize, CameraComponent::MIN_ORTHO_SIZE, CameraComponent::MAX_ORTHO_SIZE);
        if (lSize != InOutView.OrthoSize)
        {
            InOutView.OrthoSize = lSize;
            return EViewGuard::SizeClamped;
        }
        return EViewGuard::Good;
    }

    void CameraManager::ReportGuard(World& InWorld, const EntityID InCamera, const EViewGuard InGuard, const CameraView& InBad)
    {
        if (InGuard == EViewGuard::Good)
        {
            if (InCamera == m_GuardedCamera)
            {
                m_GuardedCamera = ENTITY_NONE;
                m_GuardReported = EViewGuard::Good;
            }
            return;
        }

        // Once per camera and kind: a camera giving a bad view every frame logs it once.
        if (InCamera == m_GuardedCamera && InGuard == m_GuardReported)
        {
            return;
        }

        m_GuardedCamera = InCamera;
        m_GuardReported = InGuard;

        const EntityMeta* lMeta = Entity(InCamera, &InWorld).TryGet<EntityMeta>();
        const char*       lName = lMeta != nullptr ? lMeta->Name.CStr() : "<unnamed>";
        if (InGuard == EViewGuard::Replaced)
        {
            OPAAX_LOG(LogCameraManager, Error, "Camera '{}' in '{}' gives a view that is not a number (position {}, {}, "
                                               "size {}, rotation {}): the last good view is drawn instead. Find what "
                                               "writes its Transform or its OrthoSize.",
                      lName, InWorld.GetName().CStr(), InBad.Position.x, InBad.Position.y, InBad.OrthoSize, InBad.Rotation);
        }
        else
        {
            OPAAX_LOG(LogCameraManager, Warn, "Camera '{}' in '{}' has an OrthoSize of {}, outside {} to {}: drawn "
                                              "clamped into it.",
                      lName, InWorld.GetName().CStr(), InBad.OrthoSize, CameraComponent::MIN_ORTHO_SIZE,
                      CameraComponent::MAX_ORTHO_SIZE);
        }
    }

    void CameraManager::ReportResolution(World& InWorld, const CameraResolution& InResolution)
    {
        if (InWorld.GetHandle() == m_ReportedWorld && InResolution.Count == m_ReportedCount
            && InResolution.Entity == m_ReportedCamera)
        {
            return;
        }

        m_ReportedWorld  = InWorld.GetHandle();
        m_ReportedCount  = InResolution.Count;
        m_ReportedCamera = InResolution.Entity;

        if (InResolution.Count == 0)
        {
            OPAAX_LOG(LogCameraManager, Warn, "Play world '{}' has no CameraComponent — framing with the default centred view",
                      InWorld.GetName().CStr());
            return;
        }

        Entity            lEntity = Entity(InResolution.Entity, &InWorld);
        const EntityMeta* lMeta   = lEntity.TryGet<EntityMeta>();

        const CameraComponent* lCamera = lEntity.TryGet<CameraComponent>();
        if (InResolution.Blends > 0 && lCamera != nullptr)
        {
            OPAAX_LOG(LogCameraManager, Info, "Active camera in '{}': entity '{}', blending in over {} s ({})",
                      InWorld.GetName().CStr(), lMeta != nullptr ? lMeta->Name.CStr() : "<unnamed>", lCamera->BlendIn,
                      ToString(lCamera->BlendCurve));
        }
        else
        {
            OPAAX_LOG(LogCameraManager, Info, "Active camera in '{}': entity '{}' at ({}, {}), orthoSize {}",
                      InWorld.GetName().CStr(),
                      lMeta != nullptr ? lMeta->Name.CStr() : "<unnamed>",
                      InResolution.View.Position.x, InResolution.View.Position.y, InResolution.View.OrthoSize);
        }

        if (InResolution.Tied > 1)
        {
            OPAAX_LOG(LogCameraManager, Warn, "World '{}': {} cameras share the highest Priority — the first found is "
                                              "used; raise the one that should frame the world",
                      InWorld.GetName().CStr(), InResolution.Tied);
        }
    }
}
