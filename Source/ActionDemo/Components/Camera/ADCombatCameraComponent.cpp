#include "Components/Camera/ADCombatCameraComponent.h"

#include "Animation/AnimSequenceBase.h"
#include "Character/Player/ADPlayerCharacter.h"
#include "Components/Camera/ADCameraParameterProvider.h"
#include "Components/Camera/ADCameraFrameRig.h"
#include "Components/Combat/ADCombatComponent.h"
#include "Core/CameraSystemEvaluator.h"
#include "Core/ADLog.h"
#include "Core/CameraObjectInterface.h"
#include "Core/CameraObjectInterfaceParameterDefinition.h"
#include "Core/CameraRigAsset.h"
#include "Core/CameraVariableTable.h"
#include "GameFramework/BlueprintCameraEvaluationDataRef.h"
#include "GameFramework/GameplayCameraComponent.h"

UADCombatCameraComponent::UADCombatCameraComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UADCombatCameraComponent::BeginCameraFrame(
	int32 NotifyInstanceID,
	UAnimSequenceBase* SourceAnimation,
	UCameraRigAsset* CameraRig,
	TSubclassOf<UADCameraParameterProvider> ParameterProviderClass,
	float TotalDuration,
	bool bFreezeLookInput,
	int32 OrderKey)
{
	if (NotifyInstanceID == INDEX_NONE || (CameraRig == nullptr && !bFreezeLookInput))
	{
		return;
	}

	// 极端情况下若引擎复用了仍活跃的 ID，先清旧实例，避免 Rig 与输入锁泄漏。
	if (ActiveFrames.Contains(NotifyInstanceID))
	{
		EndCameraFrame(NotifyInstanceID, nullptr, true);
	}

	FActiveCameraFrame& NewFrame = ActiveFrames.Add(NotifyInstanceID);
	NewFrame.SourceAnimation = SourceAnimation;
	NewFrame.CameraRig = CameraRig;
	NewFrame.OrderKey = OrderKey;
	NewFrame.ActivationOrder = ++NextActivationOrder;
	NewFrame.TotalDuration = FMath::Max(0.0f, TotalDuration);
	NewFrame.bFreezeLookInput = bFreezeLookInput;

	if (AADPlayerCharacter* PlayerCharacter = GetPlayerCharacter())
	{
		if (const auto* Combat = PlayerCharacter->GetCombatComponent())
		{
			const auto Snapshot = Combat->GetCombatSnapshot();
			NewFrame.ActionTag = Snapshot.CurrentActionTag;
			NewFrame.ActionSerial = Snapshot.CurrentActionSerial;
		}
		if (UGameplayCameraComponent* CameraComponent = PlayerCharacter->GetCameraComponent())
		{
			if (CameraRig && CameraComponent->HasCameraSystem())
			{
				const TSharedPtr<UE::Cameras::FCameraSystemEvaluator> Evaluator = CameraComponent->GetCameraSystemEvaluator();
				const TSharedPtr<UE::Cameras::FCameraEvaluationContext> Context = CameraComponent->GetEvaluationContext();
				if (Evaluator && Context && Evaluator->GetRootNodeEvaluator())
				{
					NewFrame.RigInstanceID = ADCameraFrameRig::Activate(
						*Evaluator->GetRootNodeEvaluator(), Context, CameraRig, OrderKey);
				}
			}
		}
	}

	if (CameraRig != nullptr && !NewFrame.RigInstanceID.IsValid())
	{
		UE_LOG(LogActionDemo, Warning, TEXT("Camera Frame 启动 Rig 失败：NotifyInstanceID=%d Animation=%s Rig=%s"),
			NotifyInstanceID, *GetNameSafe(SourceAnimation), *GetNameSafe(CameraRig));
	}

	if (NewFrame.RigInstanceID.IsValid() && ParameterProviderClass && !ParameterProviderClass->HasAnyClassFlags(CLASS_Abstract))
	{
		// Modifier Rig 的外部参数不一定预分配在主相机的 Evaluation Data 中。
		// 首次回调前注册并写入默认值，重叠窗口保留现有实例的值。
		if (!FindParameterWriter(CameraRig))
		{
			RestoreRigParameters(CameraRig);
		}
		UADCameraParameterProvider* Provider = NewObject<UADCameraParameterProvider>(this, ParameterProviderClass);
		NewFrame.ParameterProvider = Provider;
		ActiveParameterProviders.Add(Provider);
		const FADCameraParameterUpdateContext Context = BuildParameterContext(NewFrame, 0.0f);
		Provider->OnCameraFrameStarted(Context);
		// 蓝图的 Started 可以主动中断窗口，之后不能继续访问旧 TMap 元素。
		const FActiveCameraFrame* Active = ActiveFrames.Find(NotifyInstanceID);
		if (Active && Active->ParameterProvider.Get() == Provider && FindParameterWriter(CameraRig) == Active)
		{
			Provider->UpdateCameraParameters(Context);
		}
	}

	RefreshLookInputLock();
}

void UADCombatCameraComponent::UpdateCameraFrame(
	int32 NotifyInstanceID,
	UAnimSequenceBase* SourceAnimation,
	float ElapsedTime)
{
	FActiveCameraFrame* Frame = ActiveFrames.Find(NotifyInstanceID);
	if (Frame == nullptr || Frame->SourceAnimation.Get() != SourceAnimation)
	{
		return;
	}

	const float PreviousTime = Frame->ElapsedTime;
	Frame->ElapsedTime = FMath::Clamp(ElapsedTime, 0.f, Frame->TotalDuration);
	if (UADCameraParameterProvider* Provider = Frame->ParameterProvider.Get();
		Provider && FindParameterWriter(Frame->CameraRig.Get()) == Frame)
	{
		Provider->UpdateCameraParameters(BuildParameterContext(*Frame, Frame->ElapsedTime - PreviousTime));
	}
}

void UADCombatCameraComponent::EndCameraFrame(
	int32 NotifyInstanceID,
	UAnimSequenceBase* SourceAnimation,
	bool bImmediately)
{
	FActiveCameraFrame* Frame = ActiveFrames.Find(NotifyInstanceID);
	if (Frame == nullptr)
	{
		return;
	}

	// SourceAnimation 为空只用于组件内部强制清理；正常 NotifyEnd 必须匹配 Begin 来源。
	if (SourceAnimation != nullptr && Frame->SourceAnimation.Get() != SourceAnimation)
	{
		return;
	}

	// 先移出活动集合，再回调蓝图，避免重入 End 或新窗口覆盖本次清理。
	const FActiveCameraFrame Ending = *Frame;
	ActiveFrames.Remove(NotifyInstanceID);
	if (UADCameraParameterProvider* Provider = Ending.ParameterProvider.Get())
	{
		Provider->OnCameraFrameEnded(BuildParameterContext(Ending, 0.0f));
		ActiveParameterProviders.RemoveSingleSwap(Provider);
	}
	if (Ending.RigInstanceID.IsValid())
	{
		AADPlayerCharacter* Player = GetPlayerCharacter();
		if (auto* Camera = Player ? Player->GetCameraComponent() : nullptr; Camera && Camera->HasCameraSystem())
		{
			Camera->StopCameraModifierRig(Ending.RigInstanceID, bImmediately);
			RestoreRigParameters(Ending.CameraRig.Get());
		}
	}
	RefreshLookInputLock();
}

void UADCombatCameraComponent::ResetCameraFrames(bool bImmediately)
{
	TArray<int32> NotifyInstanceIDs;
	ActiveFrames.GetKeys(NotifyInstanceIDs);
	for (const int32 NotifyInstanceID : NotifyInstanceIDs)
	{
		EndCameraFrame(NotifyInstanceID, nullptr, bImmediately);
	}
}

void UADCombatCameraComponent::BeginPlay()
{
	Super::BeginPlay();
	if (auto* Player = GetPlayerCharacter(); Player && Player->GetCombatComponent())
	{
		Player->GetCombatComponent()->OnCombatActionEnded.AddUObject(this, &ThisClass::HandleActionEnded);
	}
}

void UADCombatCameraComponent::HandleActionEnded(FGameplayTag ActionTag, int32 ActionSerial)
{
	// 取消后原 Montage 可能停更。回调中的新窗口不能被旧动作的清理误删。
	TArray<int32> Ids;
	ActiveFrames.GetKeys(Ids);
	for (int32 Id : Ids)
	{
		if (const auto* Frame = ActiveFrames.Find(Id);
			Frame && Frame->ActionSerial == ActionSerial && Frame->ActionTag == ActionTag)
		{
			EndCameraFrame(Id, nullptr, true);
		}
	}
}

void UADCombatCameraComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (auto* Player = GetPlayerCharacter(); Player && Player->GetCombatComponent())
	{
		Player->GetCombatComponent()->OnCombatActionEnded.RemoveAll(this);
	}
	ResetCameraFrames(true);
	Super::EndPlay(EndPlayReason);
}

AADPlayerCharacter* UADCombatCameraComponent::GetPlayerCharacter() const
{
	return Cast<AADPlayerCharacter>(GetOwner());
}

FADCameraParameterUpdateContext UADCombatCameraComponent::BuildParameterContext(
	const FActiveCameraFrame& Frame,
	float DeltaTime) const
{
	FADCameraParameterUpdateContext Context;
	Context.PlayerCharacter = GetPlayerCharacter();
	Context.SourceAnimation = Frame.SourceAnimation.Get();
	Context.CameraRig = Frame.CameraRig.Get();
	Context.DeltaTime = FMath::Max(0.0f, DeltaTime);
	Context.ElapsedTime = Frame.ElapsedTime;
	Context.TotalDuration = Frame.TotalDuration;
	Context.NormalizedTime = Frame.TotalDuration > UE_SMALL_NUMBER
		? FMath::Clamp(Frame.ElapsedTime / Frame.TotalDuration, 0.0f, 1.0f)
		: 0.0f;
	if (Context.PlayerCharacter != nullptr && Context.PlayerCharacter->GetCameraComponent() != nullptr
		&& Context.PlayerCharacter->GetCameraComponent()->GetEvaluationContext().IsValid())
	{
		Context.CameraData = Context.PlayerCharacter->GetCameraComponent()->GetInitialResult();
	}
	return Context;
}

const UADCombatCameraComponent::FActiveCameraFrame* UADCombatCameraComponent::FindParameterWriter(const UCameraRigAsset* CameraRig) const
{
	const FActiveCameraFrame* Best = nullptr;
	for (const auto& Pair : ActiveFrames)
	{
		const auto& Frame = Pair.Value;
		if (Frame.CameraRig.Get() != CameraRig || !Frame.ParameterProvider.IsValid()) continue;
		if (!Best || Frame.OrderKey > Best->OrderKey
			|| (Frame.OrderKey == Best->OrderKey && Frame.ActivationOrder > Best->ActivationOrder))
		{
			Best = &Frame;
		}
	}
	return Best;
}

void UADCombatCameraComponent::RestoreRigParameters(UCameraRigAsset* CameraRig)
{
	if (!CameraRig) return;
	if (const auto* Writer = FindParameterWriter(CameraRig))
	{
		Writer->ParameterProvider->UpdateCameraParameters(BuildParameterContext(*Writer, 0.f));
		return;
	}

	// SetDefaultCameraRigParameters 只写尚未赋值的参数。使用空表生成此 Rig 的默认值，
	// 再合并已写项，避免共享 Context 读到上次窗口值或丢失锁敌等其他 Rig 的变量。
	auto* Player = GetPlayerCharacter();
	auto* Camera = Player ? Player->GetCameraComponent() : nullptr;
	if (!Camera || !Camera->GetEvaluationContext().IsValid() || CameraRig->GetParameterDefinitions().IsEmpty()) return;
	auto* Current = Camera->GetInitialResult().GetResult();
	if (!Current) return;

	auto Defaults = FBlueprintCameraEvaluationDataRef::MakeOwningRef();
	auto* Result = Defaults.GetResult();
	bool bHasData = false;
	for (const auto& Definition : CameraRig->GetParameterDefinitions())
	{
		if (Definition.ParameterType != ECameraObjectInterfaceParameterType::Blendable)
		{
			bHasData = true;
			continue;
		}
		const auto* Parameter = CameraRig->Interface.FindBlendableParameterByGuid(Definition.ParameterGuid);
		if (!Parameter)
		{
			UE_LOG(LogActionDemo, Warning, TEXT("Camera Rig %s 的参数 %s 与已构建接口不一致"),
				*GetNameSafe(CameraRig), *Definition.ParameterName.ToString());
			return;
		}
		auto Variable = Parameter->GetVariableDefinition();
		Variable.bIsPrivate = false;
		Result->VariableTable.AddVariable(Variable);
	}

	// UE 5.8 未导出该 C++ 符号，使用公开蓝图函数的反射入口。
	struct FDefaultParameterArgs
	{
		FBlueprintCameraEvaluationDataRef CameraData;
		const UCameraRigAsset* Rig;
	};
	FDefaultParameterArgs Args{Defaults, CameraRig};
	auto* Library = GetMutableDefault<UBlueprintCameraEvaluationDataFunctionLibrary>();
	Library->ProcessEvent(Library->FindFunctionChecked(TEXT("SetDefaultCameraRigParameters")), &Args);

	if (bHasData)
	{
		// ContextDataTable 未单独导出 OverrideAll，合并前保留所有非参数状态。
		Result->CameraPose = Current->CameraPose;
		Result->CameraRigJoints = Current->CameraRigJoints;
		Result->PostProcessSettings = Current->PostProcessSettings;
		Result->bIsCameraCut = Current->bIsCameraCut;
		Result->bIsValid = Current->bIsValid;
		Current->OverrideAll(*Result);
	}
	else
	{
		Current->VariableTable.OverrideAll(Result->VariableTable);
	}
}

void UADCombatCameraComponent::RefreshLookInputLock() const
{
	bool bShouldLockLookInput = false;
	for (const TPair<int32, FActiveCameraFrame>& Pair : ActiveFrames)
	{
		if (Pair.Value.bFreezeLookInput)
		{
			bShouldLockLookInput = true;
			break;
		}
	}

	if (AADPlayerCharacter* PlayerCharacter = GetPlayerCharacter())
	{
		PlayerCharacter->SetCombatCameraLookInputLocked(bShouldLockLookInput);
	}
}
