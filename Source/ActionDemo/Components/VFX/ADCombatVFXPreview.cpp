#include "Components/VFX/ADCombatVFXPreview.h"

#if WITH_EDITOR

#include "AbilitySystem/Data/ADCombatActionData.h"
#include "Animation/AnimSequenceBase.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "Components/MeshComponent.h"
#include "Components/SceneComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/VFX/ADCombatVFXComponent.h"
#include "Components/VFX/ADCombatVFXProfile.h"
#include "Core/ADLog.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "Modules/ModuleManager.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"

namespace
{
	struct FPreviewWindowInstance
	{
		TWeakObjectPtr<USkeletalMeshComponent> PreviewMesh;
		TWeakObjectPtr<UNiagaraComponent> Component;
		FName EventId;
		uint32 NotifyInstanceId = 0;
		bool bAllowTail = true;
	};

	TArray<FPreviewWindowInstance> ActivePreviewWindows;
	TMap<TWeakObjectPtr<UAnimSequenceBase>, TWeakObjectPtr<UADCombatActionData>> CachedActionDataByAnimation;

	void StopWindow(FPreviewWindowInstance& Instance)
	{
		UNiagaraComponent* Component = Instance.Component.Get();
		if (!Component)
		{
			return;
		}

		if (Instance.bAllowTail)
		{
			// 预览世界不依赖 Niagara World Pool；停止发射后由 AutoDestroy 等待尾迹自然结束。
			Component->Deactivate();
		}
		else
		{
			Component->DestroyComponent();
		}
	}

	void CleanupInvalidWindows()
	{
		for (int32 Index = ActivePreviewWindows.Num() - 1; Index >= 0; --Index)
		{
			if (!ActivePreviewWindows[Index].PreviewMesh.IsValid() || !ActivePreviewWindows[Index].Component.IsValid())
			{
				ActivePreviewWindows.RemoveAtSwap(Index);
			}
		}
	}

	void GatherAttachedMeshes(const USceneComponent* Parent, TArray<UMeshComponent*>& OutMeshes)
	{
		if (!Parent)
		{
			return;
		}

		for (USceneComponent* Child : Parent->GetAttachChildren())
		{
			if (UMeshComponent* ChildMesh = Cast<UMeshComponent>(Child))
			{
				OutMeshes.Add(ChildMesh);
			}
			GatherAttachedMeshes(Child, OutMeshes);
		}
	}

	UMeshComponent* ResolveAttachComponent(USkeletalMeshComponent* PreviewMesh, const FADCombatVFXEvent& Event)
	{
		if (!PreviewMesh)
		{
			return nullptr;
		}

		const auto HasSocket = [&Event](const UMeshComponent* Component)
		{
			return Component && Component->IsRegistered() && Component->DoesSocketExist(Event.AttachSocketName);
		};
		const auto HasTag = [&Event](const UMeshComponent* Component)
		{
			return Event.AttachComponentTag.IsNone() || Component->ComponentHasTag(Event.AttachComponentTag);
		};

		if (HasSocket(PreviewMesh) && HasTag(PreviewMesh))
		{
			return PreviewMesh;
		}

		TArray<UMeshComponent*> AttachedMeshes;
		GatherAttachedMeshes(PreviewMesh, AttachedMeshes);
		TArray<UMeshComponent*> Matches;
		for (UMeshComponent* Candidate : AttachedMeshes)
		{
			if (HasSocket(Candidate) && HasTag(Candidate))
			{
				Matches.Add(Candidate);
			}
		}

		if (Matches.Num() == 1)
		{
			return Matches[0];
		}

		// Animation Editor 的 Preview Attached Asset 通常无法配置组件 Tag；Socket 唯一时允许仅预览降级。
		if (Matches.IsEmpty() && !Event.AttachComponentTag.IsNone())
		{
			TArray<UMeshComponent*> SocketMatches;
			if (HasSocket(PreviewMesh))
			{
				SocketMatches.Add(PreviewMesh);
			}
			for (UMeshComponent* Candidate : AttachedMeshes)
			{
				if (HasSocket(Candidate))
				{
					SocketMatches.Add(Candidate);
				}
			}
			if (SocketMatches.Num() == 1)
			{
				UE_LOG(LogActionDemo, Warning, TEXT("[ActionDemo] Montage VFX 预览未找到组件 Tag，已按唯一 Socket 降级匹配。Event=%s Socket=%s Tag=%s"),
					*Event.EventId.ToString(), *Event.AttachSocketName.ToString(), *Event.AttachComponentTag.ToString());
				return SocketMatches[0];
			}
			Matches = MoveTemp(SocketMatches);
		}

		UE_LOG(LogActionDemo, Warning, TEXT("[ActionDemo] Montage VFX 预览无法唯一解析 Socket。Event=%s Socket=%s Tag=%s MatchCount=%d"),
			*Event.EventId.ToString(), *Event.AttachSocketName.ToString(), *Event.AttachComponentTag.ToString(), Matches.Num());
		return nullptr;
	}

	void ApplyUserParameters(UNiagaraComponent* Component, const FADCombatVFXEvent& Event)
	{
		if (!Component)
		{
			return;
		}

		for (const FADCombatVFXUserParameter& Parameter : Event.UserParameters)
		{
			switch (Parameter.Type)
			{
			case EADCombatVFXUserParameterType::Float:
				Component->SetVariableFloat(Parameter.ParameterName, Parameter.FloatValue);
				break;
			case EADCombatVFXUserParameterType::Int:
				Component->SetVariableInt(Parameter.ParameterName, Parameter.IntValue);
				break;
			case EADCombatVFXUserParameterType::Bool:
				Component->SetVariableBool(Parameter.ParameterName, Parameter.BoolValue);
				break;
			case EADCombatVFXUserParameterType::Vector:
				Component->SetVariableVec3(Parameter.ParameterName, Parameter.VectorValue);
				break;
			case EADCombatVFXUserParameterType::LinearColor:
				Component->SetVariableLinearColor(Parameter.ParameterName, Parameter.LinearColorValue);
				break;
			case EADCombatVFXUserParameterType::Object:
				Component->SetVariableObject(Parameter.ParameterName, Parameter.ObjectValue);
				break;
			default:
				break;
			}
		}
	}

	UNiagaraComponent* SpawnPreviewEvent(USkeletalMeshComponent* PreviewMesh, const FADCombatVFXEvent& Event)
	{
		if (!PreviewMesh || !Event.NiagaraSystem)
		{
			return nullptr;
		}

		// EditorPreview World 使用非池化实例，行为与引擎自带 Niagara AnimNotify 一致且不会依赖 PIE Pool Manager。
		constexpr ENCPoolMethod PoolMethod = ENCPoolMethod::None;
		const FTransform RelativeTransform = Event.MakeRelativeTransform();
		UNiagaraComponent* SpawnedComponent = nullptr;
		if (Event.SpawnMode == EADCombatVFXSpawnMode::Attached)
		{
			UMeshComponent* AttachComponent = ResolveAttachComponent(PreviewMesh, Event);
			if (!AttachComponent)
			{
				return nullptr;
			}
			SpawnedComponent = UNiagaraFunctionLibrary::SpawnSystemAttached(Event.NiagaraSystem, AttachComponent, Event.AttachSocketName,
				RelativeTransform.GetLocation(), Event.RelativeRotation, RelativeTransform.GetScale3D(),
				EAttachLocation::SnapToTarget, true, PoolMethod, false, false);
		}
		else if (Event.SpawnMode == EADCombatVFXSpawnMode::AtSocketSnapshot)
		{
			const UMeshComponent* AttachComponent = ResolveAttachComponent(PreviewMesh, Event);
			if (!AttachComponent)
			{
				return nullptr;
			}
			const FTransform SocketTransform = AttachComponent->GetSocketTransform(Event.AttachSocketName, RTS_World);
			const FTransform SocketWithoutScale(SocketTransform.GetRotation(), SocketTransform.GetLocation(), FVector::OneVector);
			const FTransform SnapshotTransform = RelativeTransform * SocketWithoutScale;
			SpawnedComponent = UNiagaraFunctionLibrary::SpawnSystemAtLocation(PreviewMesh, Event.NiagaraSystem,
				SnapshotTransform.GetLocation(), SnapshotTransform.Rotator(), SnapshotTransform.GetScale3D(), true, false, PoolMethod, false);
		}
		else if (Event.SpawnMode == EADCombatVFXSpawnMode::AtCharacterLocation || Event.SpawnMode == EADCombatVFXSpawnMode::AtCharacterFeet)
		{
			// 独立动画预览的网格原点已在脚下，没有角色胶囊。
			const ACharacter* Character = Cast<ACharacter>(PreviewMesh->GetOwner());
			const FTransform WorldTransform = Character ? UADCombatVFXComponent::BuildCharacterTransform(Event, *Character) : RelativeTransform * PreviewMesh->GetComponentTransform();
			SpawnedComponent = UNiagaraFunctionLibrary::SpawnSystemAtLocation(PreviewMesh, Event.NiagaraSystem,
				WorldTransform.GetLocation(), WorldTransform.Rotator(), WorldTransform.GetScale3D(), true, false, PoolMethod, false);
		}
		else
		{
			UE_LOG(LogActionDemo, Warning, TEXT("[ActionDemo] Montage VFX 预览不支持命中位置事件。Event=%s"), *Event.EventId.ToString());
			return nullptr;
		}

		if (!SpawnedComponent)
		{
			UE_LOG(LogActionDemo, Warning, TEXT("[ActionDemo] Montage VFX 预览生成 Niagara 失败。Event=%s System=%s"),
				*Event.EventId.ToString(), *GetNameSafe(Event.NiagaraSystem));
			return nullptr;
		}

		ApplyUserParameters(SpawnedComponent, Event);
		SpawnedComponent->Activate(true);
		return SpawnedComponent;
	}

	const UADCombatVFXProfile* ResolvePreviewProfile(const UAnimSequenceBase* SourceAnimation, const UADCombatVFXProfile* ExplicitProfile)
	{
		if (ExplicitProfile)
		{
			return ExplicitProfile;
		}
		if (!SourceAnimation)
		{
			return nullptr;
		}

		UAnimSequenceBase* MutableAnimation = const_cast<UAnimSequenceBase*>(SourceAnimation);
		if (const TWeakObjectPtr<UADCombatActionData>* Cached = CachedActionDataByAnimation.Find(MutableAnimation))
		{
			if (const UADCombatActionData* ActionData = Cached->Get(); ActionData && ActionData->AttackMontage == SourceAnimation)
			{
				return ActionData->CombatVFXProfile;
			}
			CachedActionDataByAnimation.Remove(MutableAnimation);
		}

		FAssetRegistryModule& AssetRegistryModule = FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry"));
		FARFilter Filter;
		Filter.ClassPaths.Add(UADCombatActionData::StaticClass()->GetClassPathName());
		Filter.bRecursiveClasses = true;
		TArray<FAssetData> AssetDataList;
		AssetRegistryModule.Get().GetAssets(Filter, AssetDataList);

		UADCombatActionData* FirstMatch = nullptr;
		const UADCombatVFXProfile* ResolvedProfile = nullptr;
		for (const FAssetData& AssetData : AssetDataList)
		{
			UADCombatActionData* ActionData = Cast<UADCombatActionData>(AssetData.GetAsset());
			if (!ActionData || ActionData->AttackMontage != SourceAnimation || !ActionData->CombatVFXProfile)
			{
				continue;
			}
			if (ResolvedProfile && ResolvedProfile != ActionData->CombatVFXProfile)
			{
				UE_LOG(LogActionDemo, Warning, TEXT("[ActionDemo] Montage 被多个不同 VFX Profile 的 ActionData 引用，预览 Notify 必须显式配置 PreviewProfile。Montage=%s"),
					*GetNameSafe(SourceAnimation));
				return nullptr;
			}
			FirstMatch = FirstMatch ? FirstMatch : ActionData;
			ResolvedProfile = ActionData->CombatVFXProfile;
		}

		if (FirstMatch)
		{
			CachedActionDataByAnimation.Add(MutableAnimation, FirstMatch);
		}
		return ResolvedProfile;
	}

	const FADCombatVFXEvent* ResolvePreviewEvent(const UAnimSequenceBase* SourceAnimation, const UADCombatVFXProfile* ExplicitProfile,
		const FName EventId, const EADCombatVFXEventKind ExpectedKind)
	{
		const UADCombatVFXProfile* Profile = ResolvePreviewProfile(SourceAnimation, ExplicitProfile);
		if (!Profile)
		{
			UE_LOG(LogActionDemo, Warning, TEXT("[ActionDemo] Montage VFX 预览无法解析 Profile；请配置 ActionData.CombatVFXProfile 或 Notify.PreviewProfile。Montage=%s Event=%s"),
				*GetNameSafe(SourceAnimation), *EventId.ToString());
			return nullptr;
		}

		const FADCombatVFXEvent* Event = Profile->FindEvent(EventId);
		if (!Event || !Event->NiagaraSystem)
		{
			UE_LOG(LogActionDemo, Warning, TEXT("[ActionDemo] Montage VFX 预览事件不存在或未配置 Niagara。Profile=%s Event=%s"),
				*GetNameSafe(Profile), *EventId.ToString());
			return nullptr;
		}
		if (Event->EventKind != ExpectedKind)
		{
			UE_LOG(LogActionDemo, Warning, TEXT("[ActionDemo] Montage VFX 预览事件类型与 Notify 不匹配。Profile=%s Event=%s"),
				*GetNameSafe(Profile), *EventId.ToString());
			return nullptr;
		}
		return Event;
	}
}

bool ADCombatVFXPreview::IsPreviewMesh(const USkeletalMeshComponent* MeshComponent)
{
	const UWorld* World = MeshComponent ? MeshComponent->GetWorld() : nullptr;
	return World && World->WorldType == EWorldType::EditorPreview;
}

void ADCombatVFXPreview::PlayBurst(USkeletalMeshComponent* MeshComponent, const UAnimSequenceBase* SourceAnimation,
	const UADCombatVFXProfile* Profile, const FName EventId)
{
	if (const FADCombatVFXEvent* Event = ResolvePreviewEvent(SourceAnimation, Profile, EventId, EADCombatVFXEventKind::Burst))
	{
		SpawnPreviewEvent(MeshComponent, *Event);
	}
}

void ADCombatVFXPreview::BeginWindow(USkeletalMeshComponent* MeshComponent, const UAnimSequenceBase* SourceAnimation,
	const UADCombatVFXProfile* Profile, const FName EventId, const uint32 NotifyInstanceId)
{
	CleanupInvalidWindows();
	for (int32 Index = ActivePreviewWindows.Num() - 1; Index >= 0; --Index)
	{
		FPreviewWindowInstance& Existing = ActivePreviewWindows[Index];
		if (Existing.PreviewMesh == MeshComponent && Existing.EventId == EventId && Existing.NotifyInstanceId == NotifyInstanceId)
		{
			StopWindow(Existing);
			ActivePreviewWindows.RemoveAtSwap(Index);
		}
	}

	const FADCombatVFXEvent* Event = ResolvePreviewEvent(SourceAnimation, Profile, EventId, EADCombatVFXEventKind::Window);
	if (!Event)
	{
		return;
	}

	if (UNiagaraComponent* Component = SpawnPreviewEvent(MeshComponent, *Event))
	{
		FPreviewWindowInstance& Instance = ActivePreviewWindows.AddDefaulted_GetRef();
		Instance.PreviewMesh = MeshComponent;
		Instance.Component = Component;
		Instance.EventId = EventId;
		Instance.NotifyInstanceId = NotifyInstanceId;
		Instance.bAllowTail = Event->bAllowTailAfterWindow;
	}
}

void ADCombatVFXPreview::EndWindow(USkeletalMeshComponent* MeshComponent, const FName EventId, const uint32 NotifyInstanceId)
{
	CleanupInvalidWindows();
	for (int32 Index = ActivePreviewWindows.Num() - 1; Index >= 0; --Index)
	{
		FPreviewWindowInstance& Instance = ActivePreviewWindows[Index];
		if (Instance.PreviewMesh == MeshComponent && Instance.EventId == EventId && Instance.NotifyInstanceId == NotifyInstanceId)
		{
			StopWindow(Instance);
			ActivePreviewWindows.RemoveAtSwap(Index);
		}
	}
}

#endif
