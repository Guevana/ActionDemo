#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "ADCombatVFXProfile.generated.h"

class UNiagaraSystem;

UENUM(BlueprintType)
enum class EADCombatVFXEventKind : uint8
{
	Burst,
	Window,
	Hit
};

UENUM(BlueprintType)
enum class EADCombatVFXSpawnMode : uint8
{
	Attached,
	AtSocketSnapshot,
	AtCharacterLocation,
	AtHitLocation,
	// 触发帧的脚下可行走面快照。附近无地面时取胶囊底部，不跟随角色移动。
	AtCharacterFeet
};

UENUM(BlueprintType)
enum class EADCombatVFXUserParameterType : uint8
{
	Float,
	Int,
	Bool,
	Vector,
	LinearColor,
	Object
};

USTRUCT(BlueprintType)
struct FADCombatVFXUserParameter
{
	GENERATED_BODY()

	// 使用 Niagara 完整用户参数名，例如 User.Tint。
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="ActionDemo|VFX")
	FName ParameterName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="ActionDemo|VFX")
	EADCombatVFXUserParameterType Type = EADCombatVFXUserParameterType::Float;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="ActionDemo|VFX", meta=(EditCondition="Type == EADCombatVFXUserParameterType::Float", EditConditionHides))
	float FloatValue = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="ActionDemo|VFX", meta=(EditCondition="Type == EADCombatVFXUserParameterType::Int", EditConditionHides))
	int32 IntValue = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="ActionDemo|VFX", meta=(EditCondition="Type == EADCombatVFXUserParameterType::Bool", EditConditionHides))
	bool BoolValue = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="ActionDemo|VFX", meta=(EditCondition="Type == EADCombatVFXUserParameterType::Vector", EditConditionHides))
	FVector VectorValue = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="ActionDemo|VFX", meta=(EditCondition="Type == EADCombatVFXUserParameterType::LinearColor", EditConditionHides))
	FLinearColor LinearColorValue = FLinearColor::White;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="ActionDemo|VFX", meta=(EditCondition="Type == EADCombatVFXUserParameterType::Object", EditConditionHides))
	TObjectPtr<UObject> ObjectValue = nullptr;
};

USTRUCT(BlueprintType)
struct FADCombatVFXEvent
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="ActionDemo|VFX")
	FName EventId;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="ActionDemo|VFX")
	EADCombatVFXEventKind EventKind = EADCombatVFXEventKind::Burst;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="ActionDemo|VFX")
	TObjectPtr<UNiagaraSystem> NiagaraSystem = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="ActionDemo|VFX")
	EADCombatVFXSpawnMode SpawnMode = EADCombatVFXSpawnMode::Attached;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="ActionDemo|VFX", meta=(EditCondition="SpawnMode == EADCombatVFXSpawnMode::Attached || SpawnMode == EADCombatVFXSpawnMode::AtSocketSnapshot", EditConditionHides))
	FName AttachSocketName;

	// 可选定向标签。为空时主 Mesh 优先，否则在其挂载的网格体组件中要求 Socket 唯一匹配。
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="ActionDemo|VFX", meta=(EditCondition="SpawnMode == EADCombatVFXSpawnMode::Attached || SpawnMode == EADCombatVFXSpawnMode::AtSocketSnapshot", EditConditionHides))
	FName AttachComponentTag;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="ActionDemo|VFX|Transform")
	FVector RelativeLocation = FVector::ZeroVector;

	// 直接保存欧拉角，避免 FTransform 的四元数回转在详情面板中把 Pitch 改写为等价的 180/-180 表示。
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="ActionDemo|VFX|Transform")
	FRotator RelativeRotation = FRotator::ZeroRotator;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="ActionDemo|VFX|Transform")
	FVector RelativeScale = FVector::OneVector;

	FTransform MakeRelativeTransform() const
	{
		return FTransform(RelativeRotation, RelativeLocation, RelativeScale);
	}

	// 在 Niagara 首次激活前写入，参数名必须位于 User 命名空间。
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="ActionDemo|VFX")
	TArray<FADCombatVFXUserParameter> UserParameters;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="ActionDemo|VFX", meta=(EditCondition="EventKind == EADCombatVFXEventKind::Window", EditConditionHides))
	bool bAllowTailAfterWindow = true;
};

UCLASS(BlueprintType)
class ACTIONDEMO_API UADCombatVFXProfile : public UDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="ActionDemo|VFX")
	TArray<FADCombatVFXEvent> Events;

	const FADCombatVFXEvent* FindEvent(FName EventId) const;

	UFUNCTION(BlueprintPure, Category="ActionDemo|VFX")
	bool ContainsEvent(FName EventId) const { return FindEvent(EventId) != nullptr; }

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(FDataValidationContext& Context) const override;
#endif
};
