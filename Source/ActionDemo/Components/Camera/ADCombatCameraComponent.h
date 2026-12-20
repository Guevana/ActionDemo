#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "Components/ActorComponent.h"
#include "Core/CameraRigInstanceID.h"
#include "ADCombatCameraComponent.generated.h"

class AADPlayerCharacter;
class UADCameraParameterProvider;
class UAnimSequenceBase;
class UCameraRigAsset;
struct FADCameraParameterUpdateContext;

/**
 * 动作相机运行时边界。
 * 动画通知只提供时机与配置；本组件持有 Rig/动态参数 Provider 实例，并处理重叠窗口与打断清理。
 */
UCLASS(ClassGroup=(ActionDemo), BlueprintType, meta=(BlueprintSpawnableComponent))
class ACTIONDEMO_API UADCombatCameraComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UADCombatCameraComponent();

	/** 启动一个由动画通知实例唯一标识的动作相机窗口。 */
	void BeginCameraFrame(
		int32 NotifyInstanceID,
		UAnimSequenceBase* SourceAnimation,
		UCameraRigAsset* CameraRig,
		TSubclassOf<UADCameraParameterProvider> ParameterProviderClass,
		float TotalDuration,
		bool bFreezeLookInput,
		int32 OrderKey);

	/** 传入 Montage 相对于通知起点的绝对时间，支持变速、暂停及跳转。 */
	void UpdateCameraFrame(
		int32 NotifyInstanceID,
		UAnimSequenceBase* SourceAnimation,
		float ElapsedTime);

	/** 只结束匹配通知实例与来源动画的窗口，迟到回调不会停止其他窗口。 */
	void EndCameraFrame(int32 NotifyInstanceID, UAnimSequenceBase* SourceAnimation, bool bImmediately = false);

	/** 清理全部动作相机窗口，用于角色销毁或强制复位。 */
	void ResetCameraFrames(bool bImmediately = true);

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	struct FActiveCameraFrame
	{
		FGameplayTag ActionTag;
		int32 ActionSerial = INDEX_NONE;
		TWeakObjectPtr<UAnimSequenceBase> SourceAnimation;
		TWeakObjectPtr<UCameraRigAsset> CameraRig;
		TWeakObjectPtr<UADCameraParameterProvider> ParameterProvider;
		FCameraRigInstanceID RigInstanceID;
		int32 OrderKey = 0;
		uint64 ActivationOrder = 0;
		float ElapsedTime = 0.0f;
		float TotalDuration = 0.0f;
		bool bFreezeLookInput = false;
	};

	AADPlayerCharacter* GetPlayerCharacter() const;
	FADCameraParameterUpdateContext BuildParameterContext(const FActiveCameraFrame& Frame, float DeltaTime) const;
	/** 同一 Context 中同一 Rig 共享一张参数表，高 OrderKey 或同层较新实例负责写入。 */
	const FActiveCameraFrame* FindParameterWriter(const UCameraRigAsset* CameraRig) const;
	void RestoreRigParameters(UCameraRigAsset* CameraRig);
	void RefreshLookInputLock() const;
	void HandleActionEnded(FGameplayTag ActionTag, int32 ActionSerial);

	/** NotifyInstanceID 由引擎在 Begin/End 间传播，比 Notify UObject 成员更适合并发实例隔离。 */
	TMap<int32, FActiveCameraFrame> ActiveFrames;
	uint64 NextActivationOrder = 0;

	/** 每个 Camera Frame 的动态计算实例，由此数组保持 GC 引用。 */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UADCameraParameterProvider>> ActiveParameterProviders;
};
