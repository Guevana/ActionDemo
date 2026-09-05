#include "Hit/ADSetupDefenseCommandlet.h"
#include "Hit/ADPredictionBakingLibrary.h"
#include "AbilitySystem/Abilities/ADGameplayAbility_HoldParryAttack.h"
#include "AbilitySystem/Abilities/ADGameplayAbility_Dodge.h"
#include "AbilitySystem/Data/ADCombatActionData.h"
#include "AbilitySystem/Data/ADAbilitySet.h"
#include "AbilitySystem/Attributes/ADFeixueAttributeSet.h"
#include "Components/Audio/ADCombatAudioProfile.h"
#include "Components/Combat/ADHitDetectionProfile.h"
#include "Animation/Notifies/ADAnimNotifyState_HitDetection.h"
#include "Animation/Notifies/ADAnimNotify_AttackFinished.h"
#include "Animation/AnimSequence.h"
#include "Animation/AnimMontage.h"
#include "Input/Data/ADInputConfigData.h"
#include "InputAction.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "Engine/Blueprint.h"
#include "Sound/SoundBase.h"
#include "StateTree.h"
#include "StateTreeEditorData.h"
#include "StateTreeState.h"
#include "StateTreeCompiler.h"
#include "StateTreeCompilerLog.h"
#include "Tree/StateTree/Tasks/ADStateTreeTask_PlayCombatAbility.h"
#include "Tree/StateTree/Conditions/ADStateTreeCondition_AbilityMechanics.h"
#include "UObject/SavePackage.h"
#include "UObject/UnrealType.h"
#include "Misc/PackageName.h"
#include "Core/Tags/ADGameplayTags.h"
#include "Core/ADLog.h"

namespace
{
	const FString Feixue = TEXT("/Game/ActionDemo/Characters/Feixue/");
	TArray<UObject*> Changed;
	template<typename T> T* Load(const FString& Path) { return LoadObject<T>(nullptr, *Path); }
	template<typename T> T* Asset(const FString& Path)
	{
		if (auto* Existing = Load<T>(Path)) return Existing;
		return NewObject<T>(CreatePackage(*Path), *FPackageName::GetLongPackageAssetName(Path), RF_Public | RF_Standalone);
	}
	bool Save(UObject* Object)
	{
		if (!Object) return false;
		Object->MarkPackageDirty();
		FSavePackageArgs Args; Args.TopLevelFlags = RF_Public | RF_Standalone; Args.SaveFlags = SAVE_NoError;
		return UPackage::SavePackage(Object->GetPackage(), Object, *FPackageName::LongPackageNameToFilename(Object->GetPackage()->GetName(), FPackageName::GetAssetPackageExtension()), Args);
	}
	void SetTag(UObject* Object, FName Property, FGameplayTag Tag)
	{
		auto* P = FindFProperty<FStructProperty>(Object->GetClass(), Property);
		check(P); *P->ContainerPtrToValuePtr<FGameplayTag>(Object) = Tag;
	}
	void Gate(UStateTreeState* State, UClass* Ability)
	{
		for (auto& N : State->EnterConditions) if (auto* C = Cast<UADStateTreeCondition_AbilityMechanics>(N.InstanceObject)) { C->AbilityClass = Ability; return; }
		auto& Node = State->EnterConditions.AddDefaulted_GetRef();
		Node.Node.InitializeAs<FStateTreeBlueprintConditionWrapper>();
		Node.Node.GetMutable<FStateTreeBlueprintConditionWrapper>().ConditionClass = UADStateTreeCondition_AbilityMechanics::StaticClass();
		auto* C = NewObject<UADStateTreeCondition_AbilityMechanics>(State); C->AbilityClass = Ability;
		Node.InstanceObject = C; Node.ID = FGuid::NewGuid(); Node.ExpressionOperand = EStateTreeExpressionOperand::And;
	}
	bool WireStates(UStateTreeState* Parent, UClass* ProClass, UClass* HoldClass)
	{
		bool Found = false;
		const auto Children = Parent->Children;
		for (UStateTreeState* State : Children)
		{
			for (auto& Task : State->Tasks)
			{
				auto* Play = Cast<UADStateTreeTask_PlayCombatAbility>(Task.InstanceObject);
				if (!Play || Play->GetActionTag() != FGameplayTag::RequestGameplayTag(TEXT("Ability.BurstAttack.6"))) continue;
				UStateTreeState* Hold = nullptr;
				for (UStateTreeState* Sibling : Parent->Children) if (Sibling->Name == TEXT("BurstAttack06Hold")) Hold = Sibling;
				if (!Hold)
				{
					Hold = DuplicateObject<UStateTreeState>(State, Parent); Hold->Name = TEXT("BurstAttack06Hold"); Hold->ID = FGuid::NewGuid();
					for (auto& Node : Hold->Tasks) { Node.ID = FGuid::NewGuid(); if (Cast<UADStateTreeTask_PlayCombatAbility>(Node.InstanceObject)) SetTag(Node.InstanceObject, TEXT("ActionTag"), FGameplayTag::RequestGameplayTag(TEXT("Ability.BurstAttack.HoldParry"))); }
					for (auto& Node : Hold->EnterConditions) Node.ID = FGuid::NewGuid();
					for (auto& Transition : Hold->Transitions) Transition.ID = FGuid::NewGuid();
					Parent->Children.Insert(Hold, Parent->Children.IndexOfByKey(State) + 1);
				}
				if (Hold->Parameters.ID == State->Parameters.ID) Hold->Parameters.ID = FGuid::NewGuid();
    Gate(State, ProClass); Gate(Hold, HoldClass); Found = true;
    if (!Parent->Transitions.ContainsByPredicate([&](const FStateTreeTransition& T){ return T.State.ID == Hold->ID; }))
    {
     for (int32 I = 0; I < Parent->Transitions.Num(); ++I)
     {
      if (Parent->Transitions[I].State.ID != State->ID) continue;
      auto Transition = Parent->Transitions[I]; Transition.ID = FGuid::NewGuid();
      Transition.State.ID = Hold->ID; Transition.State.Name = Hold->Name;
      for (auto& Condition : Transition.Conditions) Condition.ID = FGuid::NewGuid();
      Parent->Transitions.Insert(Transition, I + 1); break;
     }
    }

    UE_LOG(LogActionDemo, Display, TEXT("Defense route parent=%s state=%s selection=%d"), *Parent->Name.ToString(), *State->Name.ToString(), int32(Parent->SelectionBehavior));
    for (const auto& T : Parent->Transitions) UE_LOG(LogActionDemo, Display, TEXT("Parent transition event=%s target=%s fallback=%d"), *T.RequiredEvent.Tag.ToString(), *T.State.Name.ToString(), int32(T.State.Fallback));
			}
			Found |= WireStates(State, ProClass, HoldClass);
		}
		return Found;
	}
}

int32 UADSetupDefenseCommandlet::Main(const FString& Params)
{
	if (Params.Contains(TEXT("InspectHold")))
	{
		const auto* Montage = Load<UAnimMontage>(Feixue + TEXT("Animations/Montages/AM_Feixue_AttackBurst06"));
		if (!Montage) return 1;
		for (const auto& Section : Montage->CompositeSections)
			UE_LOG(LogActionDemo, Display, TEXT("Hold section %s time=%.6f next=%s"), *Section.SectionName.ToString(), Section.GetTime(), *Section.NextSectionName.ToString());
		return 0;
	}
	// 所有路径均为本次确认的资产或本次新建资产；缺失时失败，不猜测替代资产。
	auto* Enemy = Load<UADCombatActionData>(TEXT("/Game/ActionDemo/Enemies/CommonMelee/GAS/DA_Enemy_NormalAttack"));
	FString Error;
	if (!UADPredictionBakingLibrary::Bake(Enemy, TEXT("/Game/ActionDemo/Enemies/CommonMelee/GAS/DA_Enemy_NormalAttackPrediction"), Error))
	{ UE_LOG(LogActionDemo, Error, TEXT("Bake failed: %s"), *Error); return 1; }
	Changed.Add(Enemy);
	auto* Audio = Load<UADCombatAudioProfile>(Feixue + TEXT("GAS/DA_Feixue_CombatAudio"));
	if (!Audio) return 1;
	Audio->Events.RemoveAll([](const FADCombatAudioEvent& E){ return E.EventId == TEXT("Defense.Parry.Success"); });
	FADCombatAudioEvent Event; Event.EventId = TEXT("Defense.Parry.Success");
	for (int32 I = 1; I <= 3; ++I)
	{
		auto* Sound = Load<USoundBase>(FString::Printf(TEXT("/Game/ActionDemo/audio/Feixue/role_Feixue_sp_parry_%02d__SFX_"), I));
		if (!Sound) return 1; Event.Variants.Add(Sound);
	}
	Audio->Events.Add(Event); Changed.Add(Audio);
	for (const FString Family : { FString(TEXT("BurstSpAttack")), FString(TEXT("BurstAirSpAttack")) })
		for (int32 I = 2; I <= 3; ++I)
		{
			auto* BP = Load<UBlueprint>(Feixue + FString::Printf(TEXT("GAS/GA_Feixue_%s_%d"), *Family, I));
			if (!BP || !BP->GeneratedClass) return 1;
			auto* GA = Cast<UADGameplayAbility_AttackBase>(BP->GeneratedClass->GetDefaultObject()); if (!GA) return 1;
			GA->bParryOnStarted = true; FBlueprintEditorUtils::MarkBlueprintAsModified(BP); Changed.Add(BP);
		}
	auto* Start = Load<UAnimSequence>(Feixue + TEXT("Animations/Sequences/Burst/AS_Feixue_AttackBurst06_Start"));
	auto* Loop = Load<UAnimSequence>(Feixue + TEXT("Animations/Sequences/Burst/AS_Feixue_AttackBurst06_Loop"));
	auto* End = Load<UAnimSequence>(Feixue + TEXT("Animations/Sequences/Burst/AS_Feixue_AttackBurst06_End"));
	auto* Template = Load<UADCombatActionData>(Feixue + TEXT("GAS/DA_Feixue_BurstSpAttack_2"));
	if (!Start || !Loop || !End || !Template) return 1;
	auto* Montage = Asset<UAnimMontage>(Feixue + TEXT("Animations/Montages/AM_Feixue_AttackBurst06"));
	Montage->SetSkeleton(Start->GetSkeleton()); Montage->SlotAnimTracks.Reset();
	auto& Slot = Montage->SlotAnimTracks.AddDefaulted_GetRef(); Slot.SlotName = Template->AttackMontage->SlotAnimTracks[0].SlotName;
	float Time = 0;
	Montage->CompositeSections.Reset(); Montage->Notifies.Reset();
	for (auto* Sequence : { Start, Loop, End })
	{
		FAnimSegment Segment; Segment.SetAnimReference(Sequence); Segment.StartPos = Time; Segment.AnimStartTime = 0;
		Segment.AnimEndTime = Sequence->GetPlayLength(); Segment.AnimPlayRate = 1; Segment.LoopingCount = 1; Slot.AnimTrack.AnimSegments.Add(Segment);
		auto& Section = Montage->CompositeSections.AddDefaulted_GetRef(); Section.SectionName = Sequence == Start ? TEXT("Start") : Sequence == Loop ? TEXT("Loop") : TEXT("End"); Section.SetTime(Time);
		Section.NextSectionName = Sequence == End ? NAME_None : FName(TEXT("Loop"));
		Time += Sequence->GetPlayLength();
	}
	Montage->SetCompositeLength(Time);
	const float EndStart = Start->GetPlayLength() + Loop->GetPlayLength();
	auto* Profile = Asset<UADHitDetectionProfile>(Feixue + TEXT("HitProfiles/HP_Feixue_BurstAttack06End"));
	auto* SourceProfile = Load<UADHitDetectionProfile>(Feixue + TEXT("HitProfiles/HP_Feixue_BurstSpAttack"));
	if (!SourceProfile) return 1;
	UEngine::CopyPropertiesForUnrelatedObjects(SourceProfile, Profile);
	Changed.Add(Profile);
	auto* Hit = NewObject<UADAnimNotifyState_HitDetection>(Montage); Hit->HitProfile = Profile;
	auto& HitEvent = Montage->Notifies.AddDefaulted_GetRef(); HitEvent.NotifyStateClass = Hit; HitEvent.NotifyName = TEXT("AD Hit Detection");
	HitEvent.Link(Montage, EndStart + End->GetPlayLength() * .15f); HitEvent.SetDuration(End->GetPlayLength() * .4f); HitEvent.EndLink.Link(Montage, HitEvent.GetTime() + HitEvent.GetDuration());
	auto& Finish = Montage->Notifies.AddDefaulted_GetRef(); Finish.Notify = NewObject<UADAnimNotify_AttackFinished>(Montage); Finish.NotifyName = TEXT("AD Attack Finished"); Finish.Link(Montage, Time - .05f);
	Montage->SortNotifies(); Montage->RefreshCacheData(); Changed.Add(Montage);
	auto* Action = Asset<UADCombatActionData>(Feixue + TEXT("GAS/DA_Feixue_BurstAttack06Hold"));
	Action->AttackMontage = Montage; Action->CombatAudioProfile = Audio; Action->DamageScale = 1; Action->CancelRules = Template->CancelRules;
	Action->CancelRules.RemoveAll([](const FADCombatCancelRule& R){ return R.InputTag == FGameplayTag::RequestGameplayTag(TEXT("Input.Attack.Light")); });
	Changed.Add(Action);
	const FString GAPath = Feixue + TEXT("GAS/GA_Feixue_BurstAttack06Hold");
	auto* HoldBP = Load<UBlueprint>(GAPath);
	if (!HoldBP) HoldBP = FKismetEditorUtilities::CreateBlueprint(UADGameplayAbility_HoldParryAttack::StaticClass(), CreatePackage(*GAPath), *FPackageName::GetLongPackageAssetName(GAPath), BPTYPE_Normal, UBlueprint::StaticClass(), UBlueprintGeneratedClass::StaticClass());
	if (!HoldBP || !HoldBP->GeneratedClass) return 1;
	auto* HoldGA = CastChecked<UADGameplayAbility_HoldParryAttack>(HoldBP->GeneratedClass->GetDefaultObject());
	HoldGA->ActionData = Action; HoldGA->InputTag = FGameplayTag::RequestGameplayTag(TEXT("Input.Attack.Trigger")); HoldGA->AbilityTag = FGameplayTag::RequestGameplayTag(TEXT("Ability.BurstAttack.HoldParry"));
	HoldGA->ActivationConditions.RequiredExactTags.AddTag(FGameplayTag::RequestGameplayTag(TEXT("State.Combat.BurstStyle")));
	HoldGA->ActivationConditions.RequiredExactTags.AddTag(FGameplayTag::RequestGameplayTag(TEXT("State.OnGround")));
	HoldGA->ActivationConditions.AttributeConditions.Reset();
	FADAbilityAttributeCondition Threshold; Threshold.Attribute = UADFeixueAttributeSet::GetHeavyPowerAttribute(); Threshold.Comparison = EADAttributeComparison::Less; Threshold.Threshold = 3;
	HoldGA->ActivationConditions.AttributeConditions.Add(Threshold);
	FBlueprintEditorUtils::MarkBlueprintAsModified(HoldBP); Changed.Add(HoldBP);
	auto* Set = Load<UADAbilitySet>(Feixue + TEXT("GAS/DA_FeixueAbilitySet")); if (!Set) return 1;
	Set->Abilities.RemoveAll([&](const FADAbilitySetAbility& A){ return A.AbilityClass == HoldBP->GeneratedClass; });
	FADAbilitySetAbility Grant; Grant.AbilityClass = HoldBP->GeneratedClass; Set->Abilities.Add(Grant);
	Set->ActionBindings.RemoveAll([](const FADAbilitySetActionBinding& A){ return A.ActionTag == FGameplayTag::RequestGameplayTag(TEXT("Ability.BurstAttack.HoldParry")); });
	FADAbilitySetActionBinding Binding; Binding.ActionTag = HoldGA->AbilityTag; Binding.AbilityClass = HoldBP->GeneratedClass; Set->ActionBindings.Add(Binding); Changed.Add(Set);
	auto* Input = Load<UADInputConfigData>(Feixue + TEXT("DA_FeixueConfig")); if (!Input) return 1;
	for (auto& B : Input->AbilityInputBindings)
	{
		if (B.InputTag != FGameplayTag::RequestGameplayTag(TEXT("Input.Attack.Trigger"))) continue;
		B.TriggerEvent = ETriggerEvent::Triggered; B.bTrackHeldInput = true;
		if (!B.InputAction) return 1;
		// 保留原有长按门槛；一次提交由按压 Serial 保证，Completed 必须留给真实松手。
		for (UInputTrigger* Trigger : B.InputAction->Triggers)
			if (auto* Hold = Cast<UInputTriggerHold>(Trigger)) Hold->bIsOneShot = false;
		Changed.Add(B.InputAction);
	}
	Input->AbilityInputBindings.RemoveAll([](const FADAbilityInputBinding& B){ return !B.InputAction && !B.InputTag.IsValid(); });
	Changed.Add(Input);
	auto* ProBP = Load<UBlueprint>(Feixue + TEXT("GAS/GA_Feixue_BurstAttack_6Pro"));
	auto* Tree = Load<UStateTree>(Feixue + TEXT("StateTree/ST_Feixue_Combat"));
	auto* TreeData = Tree ? Cast<UStateTreeEditorData>(Tree->EditorData) : nullptr;
	if (!TreeData || !ProBP) return 1;
	bool Wired = false;
	for (UStateTreeState* Root : TreeData->SubTrees) Wired |= WireStates(Root, ProBP->GeneratedClass, HoldBP->GeneratedClass);
	if (!Wired) { UE_LOG(LogActionDemo, Error, TEXT("Pro StateTree route not found")); return 1; }
	FStateTreeCompilerLog Log; FStateTreeCompiler Compiler(Log); if (!Compiler.Compile(*Tree)) { Log.DumpToLog(LogActionDemo); return 1; } Changed.Add(Tree);
	for (auto* Object : Changed) if (!Save(Object)) return 1;
	UE_LOG(LogActionDemo, Display, TEXT("Defense wiring saved %d assets"), Changed.Num());
	return 0;
}
