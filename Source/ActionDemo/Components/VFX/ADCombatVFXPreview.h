#pragma once

#include "CoreMinimal.h"

#if WITH_EDITOR

class UADCombatVFXProfile;
class UAnimSequenceBase;
class USkeletalMeshComponent;

/** Montage 编辑器预览专用入口；不参与 PIE/Game 的动作校验与实例管理。 */
namespace ADCombatVFXPreview
{
	bool IsPreviewMesh(const USkeletalMeshComponent* MeshComponent);
	void PlayBurst(USkeletalMeshComponent* MeshComponent, const UAnimSequenceBase* SourceAnimation, const UADCombatVFXProfile* Profile, FName EventId);
	void BeginWindow(USkeletalMeshComponent* MeshComponent, const UAnimSequenceBase* SourceAnimation, const UADCombatVFXProfile* Profile, FName EventId, uint32 NotifyInstanceId);
	void EndWindow(USkeletalMeshComponent* MeshComponent, FName EventId, uint32 NotifyInstanceId);
}

#endif
