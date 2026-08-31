#include "VFX/ADVFXWiringLibrary.h"
#include "AbilitySystem/Data/ADCombatActionData.h"
#include "Animation/AnimMontage.h"
#include "Animation/Notifies/ADAnimNotify_CombatVFX.h"
#include "Animation/Notifies/ADAnimNotifyState_CombatVFX.h"
#include "Animation/Notifies/ADAnimNotifyState_HitDetection.h"
#include "Components/VFX/ADCombatVFXProfile.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"
#include "UObject/UnrealType.h"

bool UADVFXWiringLibrary::DumpMontageVFXData(const UAnimMontage* Montage, FString& OutJson)
{
	if (!Montage) return false;
	TSharedRef<FJsonObject> Root=MakeShared<FJsonObject>(); TArray<TSharedPtr<FJsonValue>> Items;
	for (const FAnimNotifyEvent& N:Montage->Notifies) { TSharedRef<FJsonObject> O=MakeShared<FJsonObject>(); O->SetNumberField(TEXT("time"),N.GetTime()); O->SetNumberField(TEXT("duration"),N.GetDuration()); if(N.Notify) { O->SetStringField(TEXT("notifyClass"),N.Notify->GetClass()->GetName()); for(TFieldIterator<FObjectPropertyBase> Property(N.Notify->GetClass());Property;++Property) { if(const UObject* Value=Property->GetObjectPropertyValue_InContainer(N.Notify)) { if(Value->GetClass()->GetName()==TEXT("NiagaraSystem")) O->SetStringField(TEXT("niagaraSystem"),Value->GetPathName()); } } } if(N.NotifyStateClass) O->SetStringField(TEXT("stateClass"),N.NotifyStateClass->GetClass()->GetName()); Items.Add(MakeShared<FJsonValueObject>(O)); }
	Root->SetArrayField(TEXT("notifies"),Items); TSharedRef<TJsonWriter<>> W=TJsonWriterFactory<>::Create(&OutJson); return FJsonSerializer::Serialize(Root,W);
}

bool UADVFXWiringLibrary::AddCombatVFXNotify(UAnimMontage* Montage,float Time,FName EventId)
{
	if(!Montage||EventId.IsNone()||Time<0||Time>=Montage->GetPlayLength())return false;
	UADAnimNotify_CombatVFX* Notify=NewObject<UADAnimNotify_CombatVFX>(Montage,NAME_None,RF_Transactional); Notify->EventId=EventId;
	FAnimNotifyEvent E; E.Notify=Notify; E.SetTime(Time); E.SetDuration(0); E.TrackIndex=0; E.bTriggerOnDedicatedServer=false; E.NotifyName=*Notify->GetNotifyName(); Montage->Modify(); Montage->Notifies.Add(E); Montage->SortNotifies(); Montage->RefreshCacheData(); Montage->PostEditChange(); Montage->MarkPackageDirty(); return true;
}

bool UADVFXWiringLibrary::AddCombatVFXWindow(UAnimMontage* Montage,float Time,float Duration,FName EventId)
{
	if(!Montage||EventId.IsNone()||Time<0||Duration<=0||Time+Duration>Montage->GetPlayLength())return false;
	UADAnimNotifyState_CombatVFX* Notify=NewObject<UADAnimNotifyState_CombatVFX>(Montage,NAME_None,RF_Transactional); Notify->EventId=EventId;
	FAnimNotifyEvent E; E.NotifyStateClass=Notify; E.SetTime(Time); E.SetDuration(Duration); E.TrackIndex=0; E.bTriggerOnDedicatedServer=false; E.NotifyName=*Notify->GetNotifyName(); Montage->Modify(); Montage->Notifies.Add(E); Montage->SortNotifies(); Montage->RefreshCacheData(); Montage->PostEditChange(); Montage->MarkPackageDirty(); return true;
}

int32 UADVFXWiringLibrary::RemoveLegacyNiagaraNotifies(UAnimMontage* Montage)
{
	if(!Montage)return 0; int32 Removed=0; Montage->Modify();
	for(int32 I=Montage->Notifies.Num()-1;I>=0;--I){const FAnimNotifyEvent& N=Montage->Notifies[I]; const FString C=N.Notify?N.Notify->GetClass()->GetName():FString(); if(C.Contains(TEXT("AN_NiagraSpawn"))||Cast<UADAnimNotify_CombatVFX>(N.Notify)||Cast<UADAnimNotifyState_CombatVFX>(N.NotifyStateClass)){Montage->Notifies.RemoveAt(I);++Removed;}}
	if(Removed){Montage->SortNotifies();Montage->RefreshCacheData();Montage->PostEditChange();Montage->MarkPackageDirty();} return Removed;
}

bool UADVFXWiringLibrary::SetActionDataVFXProfile(UADCombatActionData* ActionData,UADCombatVFXProfile* Profile)
{
	if(!ActionData||!Profile)return false; ActionData->Modify();ActionData->CombatVFXProfile=Profile;ActionData->PostEditChange();ActionData->MarkPackageDirty();return true;
}
