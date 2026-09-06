#include "Components/Camera/ADCombatCameraComponent.h"

#include "Animation/AnimSequenceBase.h"
#include "Character/Player/ADPlayerCharacter.h"
#include "Components/Camera/ADCameraParameterProvider.h"
#include "Components/Camera/ADCameraFrameRig.h"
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
	NewFrame.TotalDuration = FMath::Max(0.0f, TotalDuration);
	NewFrame.bFreezeLookInput = bFreezeLookInput;

	if (AADPlayerCharacter* PlayerCharacter = GetPlayerCharacter())
	{
		if (UGameplayCameraComponent* CameraComponent = PlayerCharacter->GetCameraComponent())
		{
			if (CameraRig != nullptr)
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

	if (ParameterProviderClass != nullptr)
	{
		UADCameraParameterProvider* Provider = NewObject<UADCameraParameterProvider>(this, ParameterProviderClass);
		NewFrame.ParameterProvider = Provider;
		ActiveParameterProviders.Add(Provider);
		const FADCameraParameterUpdateContext Context = BuildParameterContext(NewFrame, 0.0f);
		Provider->OnCameraFrameStarted(Context);
		Provider->UpdateCameraParameters(Context);
	}

	RefreshLookInputLock();
}

void UADCombatCameraComponent::UpdateCameraFrame(
	int32 NotifyInstanceID,
	UAnimSequenceBase* SourceAnimation,
	float DeltaTime)
{
	FActiveCameraFrame* Frame = ActiveFrames.Find(NotifyInstanceID);
	if (Frame == nullptr || Frame->SourceAnimation.Get() != SourceAnimation)
	{
		return;
	}

	Frame->ElapsedTime = FMath::Min(Frame->ElapsedTime + FMath::Max(0.0f, DeltaTime), Frame->TotalDuration);
	if (UADCameraParameterProvider* Provider = Frame->ParameterProvider.Get())
	{
		Provider->UpdateCameraParameters(BuildParameterContext(*Frame, DeltaTime));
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

	UCameraRigAsset* EndingCameraRig = Frame->CameraRig.Get();
	if (UADCameraParameterProvider* Provider = Frame->ParameterProvider.Get())
	{
		Provider->OnCameraFrameEnded(BuildParameterContext(*Frame, 0.0f));
		ActiveParameterProviders.RemoveSingleSwap(Provider);
	}

	if (AADPlayerCharacter* PlayerCharacter = GetPlayerCharacter())
	{
		if (UGameplayCameraComponent* CameraComponent = PlayerCharacter->GetCameraComponent();
			CameraComponent != nullptr && Frame->RigInstanceID.IsValid())
		{
			CameraComponent->StopCameraModifierRig(Frame->RigInstanceID, bImmediately);
		}
	}

	ResetRigParametersIfUnused(EndingCameraRig, NotifyInstanceID);
	ActiveFrames.Remove(NotifyInstanceID);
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

void UADCombatCameraComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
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

void UADCombatCameraComponent::ResetRigParametersIfUnused(
	UCameraRigAsset* CameraRig,
	int32 EndingNotifyInstanceID)
{
	if (CameraRig == nullptr)
	{
		return;
	}

	for (const TPair<int32, FActiveCameraFrame>& Pair : ActiveFrames)
	{
		if (Pair.Key != EndingNotifyInstanceID && Pair.Value.CameraRig.Get() == CameraRig)
		{
			if (UADCameraParameterProvider* Provider = Pair.Value.ParameterProvider.Get())
			{
				Provider->UpdateCameraParameters(BuildParameterContext(Pair.Value, 0.0f));
			}
			return;
		}
	}

	AADPlayerCharacter* PlayerCharacter = GetPlayerCharacter();
	// PIE 退出时相机可能先销毁 EvaluationContext，不能再读取共享数据。
	if (PlayerCharacter != nullptr && PlayerCharacter->GetCameraComponent() != nullptr
		&& PlayerCharacter->GetCameraComponent()->GetEvaluationContext().IsValid())
	{
		FBlueprintCameraEvaluationDataRef CameraData =
			PlayerCharacter->GetCameraComponent()->GetInitialResult();
		UE::Cameras::FCameraNodeEvaluationResult* CameraResult = CameraData.GetResult();
		if (CameraResult == nullptr)
		{
			return;
		}

		bool bCanRestoreDefaults = true;
		for (const FCameraObjectInterfaceParameterDefinition& ParameterDefinition :
			CameraRig->GetParameterDefinitions())
		{
			if (ParameterDefinition.ParameterType == ECameraObjectInterfaceParameterType::Blendable)
			{
				FCameraVariableDefinition ExistingDefinition;
				if (!CameraResult->VariableTable.TryGetVariableDefinition(
					ParameterDefinition.VariableID,
					ExistingDefinition))
				{
					const UCameraObjectInterfaceBlendableParameter* BlendableParameter =
						CameraRig->Interface.FindBlendableParameterByGuid(ParameterDefinition.ParameterGuid);
					if (BlendableParameter == nullptr)
					{
						bCanRestoreDefaults = false;
						UE_LOG(
							LogActionDemo,
							Warning,
							TEXT("无法恢复 Camera Rig %s 的参数 %s：Rig Interface 与已构建参数定义不一致。"),
							*GetNameSafe(CameraRig),
							*ParameterDefinition.ParameterName.ToString());
						continue;
					}

					// Modifier Rig 的参数不一定预分配在共享 Evaluation Data 中；先补注册再写默认值。
					FCameraVariableDefinition VariableDefinition = BlendableParameter->GetVariableDefinition();
					VariableDefinition.bIsPrivate = false;
					CameraResult->VariableTable.AddVariable(VariableDefinition);
				}
			}
		}

		if (!bCanRestoreDefaults)
		{
			return;
		}

		struct FSetDefaultCameraRigParametersParams
		{
			FBlueprintCameraEvaluationDataRef CameraData;
			const UCameraRigAsset* CameraRig = nullptr;
		};
		FSetDefaultCameraRigParametersParams Params{
			CameraData,
			CameraRig};
		UBlueprintCameraEvaluationDataFunctionLibrary* FunctionLibrary =
			GetMutableDefault<UBlueprintCameraEvaluationDataFunctionLibrary>();
		// UE 5.8 未导出该 C++ 符号，但 UFUNCTION thunk 可作为稳定的跨模块调用入口。
		FunctionLibrary->ProcessEvent(
			FunctionLibrary->FindFunctionChecked(TEXT("SetDefaultCameraRigParameters")),
			&Params);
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
