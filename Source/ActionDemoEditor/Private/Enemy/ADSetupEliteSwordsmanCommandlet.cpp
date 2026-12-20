#include "Enemy/ADSetupEliteSwordsmanCommandlet.h"
#include "AssetToolsModule.h"
#include "IAssetTools.h"
#include "ControlRig.h"
#include "ControlRigObjectBinding.h"
#include "AbilitySystem/Abilities/ADGameplayAbility_AttackBase.h"
#include "AbilitySystem/Abilities/ADGameplayAbility_ReceiveHit.h"
#include "AbilitySystem/Data/ADCombatActionData.h"
#include "Character/Data/ADCharacterDefinition.h"
#include "Character/Enemy/ADEnemyCharacter.h"
#include "Character/Enemy/ADEnemyConfigData.h"
#include "AI/ADEnemyAIController.h"
#include "Animation/ADEnemyAnimInstance.h"
#include "Animation/Notifies/ADAnimNotifyState_AttackArmor.h"
#include "Animation/Notifies/ADAnimNotifyState_HitDetection.h"
#include "Animation/Notifies/ADAnimNotifyState_CombatVFX.h"
#include "Animation/Notifies/ADAnimNotify_AttackFinished.h"
#include "Components/Combat/ADHitDetectionProfile.h"
#include "Components/VFX/ADCombatVFXProfile.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/SimpleConstructionScript.h"
#include "Engine/SCS_Node.h"
#include "Hit/ADPredictionBakingLibrary.h"
#include "Animation/AnimSequence.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimData/IAnimationDataModel.h"
#include "Animation/AnimData/IAnimationDataController.h"
#include "Animation/BlendSpace.h"
#include "Animation/AnimBlueprint.h"
#include "Animation/AnimBlueprintGeneratedClass.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/SkeletalMeshSocket.h"
#include "AnimGraphNode_Root.h"
#include "AnimGraphNode_Slot.h"
#include "AnimGraphNode_SequenceEvaluator.h"
#include "AnimGraphNode_SequencePlayer.h"
#include "AnimGraphNode_BlendSpacePlayer.h"
#include "AnimGraphNode_ApplyAdditive.h"
#include "AnimGraphNode_BlendListByBool.h"
#include "AnimationGraphSchema.h"
#include "K2Node_VariableGet.h"
#include "K2Node_CallFunction.h"
#include "K2Node_VariableSet.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "StateTree.h"
#include "StateTreeEditorData.h"
#include "StateTreeSchema.h"
#include "Components/StateTreeComponentSchema.h"
#include "StateTreeState.h"
#include "StateTreeCompiler.h"
#include "StateTreeCompilerLog.h"
#include "Tree/StateTree/Tasks/ADStateTreeTask_EnemyTactics.h"
#include "Tree/StateTree/Tasks/ADStateTreeTask_PlayCombatAbility.h"
#include "Tree/StateTree/Tasks/ADStateTreeTask_WaitEnemyHitReactionMode.h"
#include "Tree/StateTree/Conditions/ADStateTreeCondition_EnemyTactics.h"
#include "Tree/StateTree/Conditions/ADStateTreeCondition_EnemyHitReactionMode.h"
#include "NiagaraSystem.h"
#include "UObject/SavePackage.h"
#include "UObject/UnrealType.h"
#include "Misc/PackageName.h"
#include "Core/ADLog.h"

namespace EliteSetup
{
const FString Root = TEXT("/Game/ActionDemo/Enemies/EliteSwordsman/");
const FString Common = TEXT("/Game/ActionDemo/Enemies/CommonMelee/");
const FString Shared = TEXT("/Game/ActionDemo/Characters/Shared/Mannequin/");
TArray<UObject*> Changed;

template<class T> T* Load(const FString& Path) { return LoadObject<T>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet); }
template<class T> T* Asset(const FString& Path)
{
	if (auto* Existing = Load<T>(Path)) return Existing;
	return NewObject<T>(CreatePackage(*Path), *FPackageName::GetLongPackageAssetName(Path), RF_Public | RF_Standalone);
}
template<class T> T* Copy(const FString& Source, const FString& Destination)
{
	if (auto* Existing = Load<T>(Destination)) return Existing;
	auto* Original = Load<T>(Source);
	if (!Original) { UE_LOG(LogActionDemo, Error, TEXT("Elite missing source %s"), *Source); return nullptr; }
	return Cast<T>(FModuleManager::LoadModuleChecked<FAssetToolsModule>(TEXT("AssetTools")).Get().DuplicateAsset(
		FPackageName::GetLongPackageAssetName(Destination), FPackageName::GetLongPackagePath(Destination), Original));
}
bool Save(UObject* Object)
{
	if (!Object) return false;
	Object->MarkPackageDirty(); FSavePackageArgs Args; Args.TopLevelFlags = RF_Public | RF_Standalone;
	return UPackage::SavePackage(Object->GetPackage(), Object,
		*FPackageName::LongPackageNameToFilename(Object->GetPackage()->GetName(), FPackageName::GetAssetPackageExtension()), Args);
}
void SetObject(UObject* Owner, FName Property, UObject* Value)
{
	auto* P = FindFProperty<FObjectPropertyBase>(Owner->GetClass(), Property); check(P); P->SetObjectPropertyValue_InContainer(Owner, Value);
}
void SetFloat(UObject* Owner, FName Property, float Value)
{
	auto* P = FindFProperty<FFloatProperty>(Owner->GetClass(), Property); check(P); P->SetPropertyValue_InContainer(Owner, Value);
}
template<class T> T* Task(UStateTreeState& State)
{
	auto& N = State.Tasks.AddDefaulted_GetRef(); N.ID = FGuid::NewGuid();
	N.Node.InitializeAs<FStateTreeBlueprintTaskWrapper>(); N.Node.GetMutable<FStateTreeBlueprintTaskWrapper>().TaskClass = T::StaticClass();
	auto* Instance = NewObject<T>(&State); N.InstanceObject = Instance; return Instance;
}
template<class T> T* Condition(TArray<FStateTreeEditorNode>& Nodes, UObject* Outer)
{
	auto& N = Nodes.AddDefaulted_GetRef(); N.ID = FGuid::NewGuid(); N.ExpressionOperand = EStateTreeExpressionOperand::And;
	N.Node.InitializeAs<FStateTreeBlueprintConditionWrapper>(); N.Node.GetMutable<FStateTreeBlueprintConditionWrapper>().ConditionClass = T::StaticClass();
	auto* Instance = NewObject<T>(Outer); N.InstanceObject = Instance; return Instance;
}
void Gate(UStateTreeState& State, EADEnemyTacticCondition Test)
{
	Condition<UADStateTreeCondition_EnemyTactics>(State.EnterConditions, &State)->Condition = Test;
}
void Transition(UStateTreeState& From, UStateTreeState& To, EStateTreeTransitionTrigger Trigger)
{
	From.AddTransition(Trigger, EStateTreeTransitionType::GotoState, &To);
}
void When(UStateTreeState& From, UStateTreeState& To, EADEnemyTacticCondition Test)
{
	auto& T = From.AddTransition(EStateTreeTransitionTrigger::OnTick, EStateTreeTransitionType::GotoState, &To);
	Condition<UADStateTreeCondition_EnemyTactics>(T.Conditions, &From)->Condition = Test;
}
UStateTree* MakeTree()
{
	auto* Tree = Asset<UStateTree>(Root + TEXT("StateTree/ST_EliteSwordsman"));
	auto* Source = Load<UStateTree>(Common + TEXT("StateTree/ST_Enemy"));
	auto* Original = Source ? Cast<UStateTreeEditorData>(Source->EditorData) : nullptr;
	if (!Original || !Original->Schema) return nullptr;
	auto* Data = NewObject<UStateTreeEditorData>(Tree); Tree->EditorData = Data;
	Data->Schema = DuplicateObject<UStateTreeSchema>(Original->Schema, Data);
	// Both context descriptors must match the native Elite controller/pawn, not the copied CommonMelee BP classes.
	for (const auto& Entry : {TPair<FName, UClass*>(TEXT("ContextActorClass"), AADEnemyCharacter::StaticClass()),
		TPair<FName, UClass*>(TEXT("AIControllerClass"), AADEnemyAIController::StaticClass())})
	{
		SetObject(Data->Schema, Entry.Key, Entry.Value);
		FProperty* Property = FindFProperty<FProperty>(Data->Schema->GetClass(), Entry.Key);
		check(Property);
		FEditPropertyChain PropertyChain; PropertyChain.AddHead(Property);
		FPropertyChangedEvent PropertyEvent(Property); FPropertyChangedChainEvent ChainEvent(PropertyChain, PropertyEvent);
		Data->Schema->PostEditChangeChainProperty(ChainEvent);
	}
	auto& Top = Data->AddRootState(); Top.Name = TEXT("Root");
	auto& Dead = Top.AddChildState(TEXT("Dead")); Gate(Dead, EADEnemyTacticCondition::Dead);
	auto& Hit = Top.AddChildState(TEXT("HitReact")); Gate(Hit, EADEnemyTacticCondition::HitReacting);
	for (auto Mode : {EADEnemyHitReactionMode::Ground, EADEnemyHitReactionMode::Air})
	{
		auto& State = Hit.AddChildState(Mode == EADEnemyHitReactionMode::Ground ? TEXT("Ground") : TEXT("Air"));
		Condition<UADStateTreeCondition_EnemyHitReactionMode>(State.EnterConditions, &State)->Configure(Mode);
		Task<UADStateTreeTask_WaitEnemyHitReactionMode>(State)->Configure(Mode);
		Transition(State, Top, EStateTreeTransitionTrigger::OnStateCompleted);
	}
	auto& Combat = Top.AddChildState(TEXT("Combat")); Gate(Combat, EADEnemyTacticCondition::HasTarget);
	When(Combat, Dead, EADEnemyTacticCondition::Dead); When(Combat, Hit, EADEnemyTacticCondition::HitReacting);
	When(Combat, Top, EADEnemyTacticCondition::NoTarget);
	auto& Approach = Combat.AddChildState(TEXT("Approach")); Gate(Approach, EADEnemyTacticCondition::NeedsApproach);
	Task<UADStateTreeTask_EnemyTactics>(Approach)->Tactic = EADEnemyTactic::Approach;
	Transition(Approach, Top, EStateTreeTransitionTrigger::OnStateCompleted);
	auto& Retreat = Combat.AddChildState(TEXT("Retreat")); Gate(Retreat, EADEnemyTacticCondition::TooClose);
	Task<UADStateTreeTask_EnemyTactics>(Retreat)->Tactic = EADEnemyTactic::Reposition;
	Transition(Retreat, Top, EStateTreeTransitionTrigger::OnStateCompleted);
	auto& Attack = Combat.AddChildState(TEXT("SelectAttack"));
	Task<UADStateTreeTask_EnemyTactics>(Attack)->Tactic = EADEnemyTactic::SelectAttack;
	auto& Face = Attack.AddChildState(TEXT("FaceTarget")); Task<UADStateTreeTask_EnemyTactics>(Face)->Tactic = EADEnemyTactic::FaceTarget;
	auto& Execute = Attack.AddChildState(TEXT("ExecuteAndRecover")); Task<UADStateTreeTask_PlayCombatAbility>(Execute);
	Data->AddPropertyBinding(Attack.Tasks[0], TEXT("SelectedAction"), Face.Tasks[0], TEXT("ActionToFace"));
	Data->AddPropertyBinding(Attack.Tasks[0], TEXT("SelectedAction"), Execute.Tasks[0], TEXT("ActionTag"));
	Transition(Face, Execute, EStateTreeTransitionTrigger::OnStateSucceeded);
	Transition(Execute, Top, EStateTreeTransitionTrigger::OnStateCompleted);
	auto& Observe = Combat.AddChildState(TEXT("Observe")); Task<UADStateTreeTask_EnemyTactics>(Observe)->Tactic = EADEnemyTactic::Reposition;
	Transition(Attack, Observe, EStateTreeTransitionTrigger::OnStateFailed);
	Transition(Observe, Top, EStateTreeTransitionTrigger::OnStateCompleted);
	auto& Idle = Top.AddChildState(TEXT("NoTarget")); Gate(Idle, EADEnemyTacticCondition::NoTarget);
	When(Idle, Dead, EADEnemyTacticCondition::Dead); When(Idle, Hit, EADEnemyTacticCondition::HitReacting); When(Idle, Top, EADEnemyTacticCondition::HasTarget);
	FStateTreeCompilerLog Log; FStateTreeCompiler Compiler(Log);
	if (!Compiler.Compile(*Tree)) { Log.DumpToLog(LogActionDemo); return nullptr; }
	Changed.Add(Tree); return Tree;
}

UAnimSequence* Sequence(const FString& Source, const FString& Name, USkeletalMesh* Mesh)
{
	auto* Result = Copy<UAnimSequence>(Source, Root + TEXT("Animations/Sequences/") + Name);
	if (!Result) return nullptr;
	if (Result->GetSkeleton() != Mesh->GetSkeleton())
	{
		const auto& From = Result->GetSkeleton()->GetReferenceSkeleton(); const auto& To = Mesh->GetSkeleton()->GetReferenceSkeleton();
		bool bSamePose = From.GetNum() == To.GetNum();
		for (int32 I = 0; bSamePose && I < From.GetNum(); ++I)
			bSamePose = From.GetBoneName(I) == To.GetBoneName(I) && From.GetParentIndex(I) == To.GetParentIndex(I)
				&& From.GetRefBonePose()[I].Equals(To.GetRefBonePose()[I], .01f);
		// 5.8 ConvertSpaces 会先拿目标 Skeleton 校验仍绑定旧 Skeleton 的 FK ControlRig。
		// 只更新对象绑定，保留旧层级/采样数据供引擎完成参考空间转换。
		TArray<UObject*> Subobjects; GetObjectsWithOuter(Result, Subobjects, EGetObjectsFlags::IncludeNestedObjects);
		for (UObject* Subobject : Subobjects)
			if (auto* Rig = Cast<UControlRig>(Subobject); Rig && Rig->GetObjectBinding()) Rig->GetObjectBinding()->BindToObject(Mesh->GetSkeleton());
		if (!Result->ReplaceSkeleton(Mesh->GetSkeleton(), !bSamePose)) return nullptr;
		Result->GetController().UpdateWithSkeleton(Mesh->GetSkeleton(), false);
	}
	Result->SetPreviewMesh(Mesh); Result->ClearRetargetSourceAsset(); Result->Notifies.Reset(); Result->bEnableRootMotion = true;
	Result->RefreshCacheData(); Changed.AddUnique(Result); return Result;
}
void Segment(UAnimMontage* Montage, UAnimSequence* Sequence, float Begin, float End, float Duration, float& Time)
{
	check(End > Begin && Duration > 0);
	FAnimSegment S; S.SetAnimReference(Sequence); S.StartPos = Time; S.AnimStartTime = Begin; S.AnimEndTime = End;
	S.AnimPlayRate = (End - Begin) / Duration; S.LoopingCount = 1;
	Montage->SlotAnimTracks[0].AnimTrack.AnimSegments.Add(S); Time += Duration;
}
void Window(UAnimMontage* Montage, UAnimNotifyState* Notify, FName Name, float Start, float End)
{
	Notify->NotifyStateBehaviorFlags |= static_cast<uint8>(EAnimNotifyStateBehaviorFlags::NoMergeOnConcurrentPlay);
	auto& E = Montage->Notifies.AddDefaulted_GetRef(); E.Guid = FGuid::NewGuid(); E.NotifyStateClass = Notify; E.NotifyName = Name;
	E.Link(Montage, Start); E.SetDuration(End - Start); E.EndLink.Link(Montage, End);
}

// 强敌的资产边界验证也使用此集合；只改变 neck_01/head 的局部旋转。
UAnimSequence* MakeFeedback(USkeletalMesh* Mesh)
{
	auto* Feedback = Sequence(Common + TEXT("Animations/Sequences/hit_light_F_head"), TEXT("AS_Elite_ArmorHit"), Mesh);
	if (!Feedback) return nullptr;
	const auto& Ref = Mesh->GetSkeleton()->GetReferenceSkeleton();
	auto& Controller = Feedback->GetController(); Controller.OpenBracket(FText::FromString(TEXT("Elite head-only additive")), false);
	const int32 Keys = Feedback->GetDataModel()->GetNumberOfKeys();
	TArray<FName> TrackNames; Feedback->GetDataModel()->GetBoneTrackNames(TrackNames);
	for (FName Name : TrackNames)
	{
		if (Name == TEXT("head") || Name == TEXT("neck_01")) continue;
		const int32 Index = Ref.FindBoneIndex(Name); if (Index == INDEX_NONE) { Controller.RemoveBoneTrack(Name, false); continue; }
		const auto& Pose = Ref.GetRefBonePose()[Index];
		TArray<FVector3f> Positions, Scales; TArray<FQuat4f> Rotations;
		Positions.Init(FVector3f(Pose.GetTranslation()), Keys); Scales.Init(FVector3f(Pose.GetScale3D()), Keys); Rotations.Init(FQuat4f(Pose.GetRotation()), Keys);
		Controller.SetBoneTrackKeys(Name, Positions, Rotations, Scales, false);
	}
	Controller.CloseBracket(false); Feedback->AdditiveAnimType = AAT_LocalSpaceBase; Feedback->RefPoseType = ABPT_RefPose;
	Feedback->bEnableRootMotion = false; Feedback->PostEditChange(); return Feedback;
}

template<class T> T* Node(UEdGraph* Graph, int32 X, int32 Y)
{
	auto* N = NewObject<T>(Graph); Graph->AddNode(N, false, false); N->CreateNewGuid(); N->PostPlacedNewNode();
	N->AllocateDefaultPins(); N->NodePosX = X; N->NodePosY = Y; return N;
}
void Link(UEdGraphNode* From, FName Output, UEdGraphNode* To, FName Input)
{
	auto* A = From->FindPin(Output); auto* B = To->FindPin(Input);
	checkf(A && B, TEXT("Elite graph pin missing: %s.%s -> %s.%s"), *From->GetClass()->GetName(), *Output.ToString(), *To->GetClass()->GetName(), *Input.ToString());
	A->MakeLinkTo(B);
}
void ReadProperty(UEdGraph* Graph, FName Property, UAnimGraphNode_Base* Target, FName Pin)
{
	for (int32 I = 0; I < Target->ShowPinForProperties.Num(); ++I)
		if (Target->ShowPinForProperties[I].PropertyName == Pin) Target->SetPinVisibility(true, I);
	auto* Get = Node<UK2Node_VariableGet>(Graph, Target->NodePosX - 200, Target->NodePosY + 100);
	Get->VariableReference.SetSelfMember(Property); Get->ReconstructNode(); Link(Get, Property, Target, Pin);
}
UBlendSpace* MakeLocomotion(USkeletalMesh* Mesh)
{
	auto* Blend = Asset<UBlendSpace>(Root + TEXT("Animations/BS_Elite_Locomotion")); Blend->SetSkeleton(Mesh->GetSkeleton());
	auto* Axes = FindFProperty<FStructProperty>(Blend->GetClass(), TEXT("BlendParameters")); check(Axes && Axes->ArrayDim == 3);
	for (int32 I = 0; I < 2; ++I)
	{
		auto* Axis = Axes->ContainerPtrToValuePtr<FBlendParameter>(Blend, I);
		Axis->DisplayName = I == 0 ? TEXT("Right") : TEXT("Forward"); Axis->Min = -450; Axis->Max = 450; Axis->GridNum = 6;
	}
	for (int32 I = Blend->GetBlendSamples().Num() - 1; I >= 0; --I) Blend->DeleteSample(I);
	struct FSample { FString Source; FVector Position; };
	const FString Sequences = Shared + TEXT("Animations/Sequences/");
	const TArray<FSample> Samples = {
		{Sequences+TEXT("Anim_ARPGSamurai_Idle1"), FVector::ZeroVector},
		{Sequences+TEXT("Anim_ARPGSamurai_Walk_Forward_Anim"), FVector(0,220,0)},
		{Sequences+TEXT("Anim_ARPGSamurai_Walk_Backward"), FVector(0,-220,0)},
		{Sequences+TEXT("Anim_ARPGSamurai_Walk_Leftward"), FVector(-220,0,0)},
		{Sequences+TEXT("Anim_ARPGSamurai_Walk_Rightward"), FVector(220,0,0)},
		{Sequences+TEXT("AS_Shared_Walk_Forward_Left"), FVector(-155.56,155.56,0)},
		{Sequences+TEXT("Anim_ARPGSamurai_Walk_Forward_Right"), FVector(155.56,155.56,0)},
		{Sequences+TEXT("Anim_ARPGSamurai_Walk_Backward_Left_Anim"), FVector(-155.56,-155.56,0)},
		{Sequences+TEXT("Anim_ARPGSamurai_Walk_Backward_Right"), FVector(155.56,-155.56,0)},
		{TEXT("/Game/ARPG_Samurai/Animations/Anim_ARPGSamurai_Sprint"), FVector(0,450,0)}
	};
	for (int32 I = 0; I < Samples.Num(); ++I)
	{
		auto* S = Sequence(Samples[I].Source, FString::Printf(TEXT("AS_Elite_Locomotion_%d"), I), Mesh); if (!S) return nullptr;
		S->bEnableRootMotion = false; S->bForceRootLock = true; S->PostEditChange();
		Blend->AddSample(S, Samples[I].Position);
	}
	Blend->ValidateSampleData(); Blend->ResampleData(); Changed.Add(Blend); return Blend;
}
UAnimBlueprint* MakeAnimBP(USkeletalMesh* Mesh, UAnimSequence* Feedback)
{
	const FString Path = Root + TEXT("Animations/ABP_EliteSwordsman");
	auto* BP = Load<UAnimBlueprint>(Path);
	if (!BP) BP = Cast<UAnimBlueprint>(FKismetEditorUtilities::CreateBlueprint(UADEnemyAnimInstance::StaticClass(), CreatePackage(*Path),
		*FPackageName::GetLongPackageAssetName(Path), BPTYPE_Normal, UAnimBlueprint::StaticClass(), UAnimBlueprintGeneratedClass::StaticClass()));
	if (!BP) return nullptr;
	BP->TargetSkeleton = Mesh->GetSkeleton(); BP->SetPreviewMesh(Mesh);
	UEdGraph* Graph = nullptr;
	for (UEdGraph* G : BP->FunctionGraphs) if (G->GetFName() == TEXT("AnimGraph")) Graph = G;
	if (!Graph) { Graph = FBlueprintEditorUtils::CreateNewGraph(BP, TEXT("AnimGraph"), UEdGraph::StaticClass(), UAnimationGraphSchema::StaticClass()); BP->FunctionGraphs.Add(Graph); }
	Graph->Nodes.Reset();
	auto* Locomotion = Node<UAnimGraphNode_BlendSpacePlayer>(Graph, 0, 0);
	auto* Blend = MakeLocomotion(Mesh); if (!Blend) return nullptr;
	Locomotion->Node.SetBlendSpace(Blend); Locomotion->ReconstructNode();
	UE_LOG(LogActionDemo, Display, TEXT("Elite locomotion axes %s [%f,%f], %s [%f,%f]"),
		*Blend->GetBlendParameter(0).DisplayName, Blend->GetBlendParameter(0).Min, Blend->GetBlendParameter(0).Max,
		*Blend->GetBlendParameter(1).DisplayName, Blend->GetBlendParameter(1).Min, Blend->GetBlendParameter(1).Max);
	ReadProperty(Graph, TEXT("MoveRight"), Locomotion, TEXT("X")); ReadProperty(Graph, TEXT("MoveForward"), Locomotion, TEXT("Y"));
	auto* Slot = Node<UAnimGraphNode_Slot>(Graph, 300, 0); Slot->Node.SlotName = TEXT("FullBodySlot");
	Link(Locomotion, TEXT("Pose"), Slot, TEXT("Source"));
	auto* Evaluate = Node<UAnimGraphNode_SequenceEvaluator>(Graph, 250, 300); Evaluate->Node.SetSequence(Feedback); Evaluate->ReconstructNode();
	ReadProperty(Graph, TEXT("ArmorHitTime"), Evaluate, TEXT("ExplicitTime"));
	auto* Add = Node<UAnimGraphNode_ApplyAdditive>(Graph, 650, 0);
	Link(Slot, TEXT("Pose"), Add, TEXT("Base")); Link(Evaluate, TEXT("Pose"), Add, TEXT("Additive"));
	ReadProperty(Graph, TEXT("ArmorHitWeight"), Add, TEXT("Alpha"));
	auto* Death = Node<UAnimGraphNode_SequencePlayer>(Graph, 650, 350);
	Death->Node.SetSequence(Load<UAnimSequence>(Common + TEXT("Animations/Sequences/Anim_ARPGSamurai_Death"))); Death->Node.SetLoopAnimation(false); Death->ReconstructNode();
	auto* Select = Node<UAnimGraphNode_BlendListByBool>(Graph, 950, 0);
	Link(Death, TEXT("Pose"), Select, TEXT("BlendPose_0")); Link(Add, TEXT("Pose"), Select, TEXT("BlendPose_1"));
	ReadProperty(Graph, TEXT("bDead"), Select, TEXT("bActiveValue"));
	auto* Output = Node<UAnimGraphNode_Root>(Graph, 1250, 0); Link(Select, TEXT("Pose"), Output, TEXT("Result"));
	FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(BP); FKismetEditorUtilities::CompileBlueprint(BP);
	if (BP->Status == BS_Error) return nullptr; Changed.Add(BP); return BP;
}

bool BakeAttacks()
{
	for (const FString Name : {TEXT("Probe"), TEXT("Combo2"), TEXT("Combo3"), TEXT("Heavy"), TEXT("Dash")})
	{
		auto* Action = Load<UADCombatActionData>(Root + TEXT("GAS/DA_Elite_") + Name);
		FString Error;
		// PostLoad assigns missing Notify GUIDs on older generated assets. Persist them
		// before fingerprinting, otherwise every fresh process observes a new GUID.
		if (Action && Action->AttackMontage && !Save(Action->AttackMontage)) return false;
		if (!Action || !UADPredictionBakingLibrary::Bake(Action, Root + TEXT("GAS/PD_Elite_") + Name, Error) || !Save(Action))
		{
			UE_LOG(LogActionDemo, Error, TEXT("Elite final bake failed: %s %s"), *Name, *Error);
			return false;
		}
	}
	return true;
}

bool ConfigureDefenseRewards()
{
	for (const FString Name : {TEXT("Dodge"), TEXT("BurstAttack06Hold"), TEXT("BurstSpAttack_2"), TEXT("BurstSpAttack_3"), TEXT("BurstAirSpAttack_2"), TEXT("BurstAirSpAttack_3")})
	{
		auto* BP = Load<UBlueprint>(TEXT("/Game/ActionDemo/Characters/Feixue/GAS/GA_Feixue_") + Name);
		if (!BP || !BP->GeneratedClass) return false;
		for (UClass* Class = BP->GeneratedClass; Class; Class = Class->GetSuperClass())
		{
			auto* ParentBP = Cast<UBlueprint>(Class->ClassGeneratedBy); if (!ParentBP) continue;
			TArray<UEdGraph*> Graphs; ParentBP->GetAllGraphs(Graphs);
			for (auto* Graph : Graphs) for (UEdGraphNode* N : Graph->Nodes)
			{
				auto* Call = Cast<UK2Node_CallFunction>(N); auto* Write = Cast<UK2Node_VariableSet>(N);
				const FName Function = Call ? Call->FunctionReference.GetMemberName() : NAME_None;
				if (Function == TEXT("FreezeCurrentAction") || Function == TEXT("SetBaseTimeScale") || Function == TEXT("SetGlobalTimeDilation")
					|| (Write && Write->VariableReference.GetMemberName() == TEXT("CustomTimeDilation")))
				{
					UE_LOG(LogActionDemo, Error, TEXT("Defense reward legacy time wiring requires migration: %s/%s"), *ParentBP->GetPathName(), *Graph->GetName()); return false;
				}
			}
		}
		auto* CDO = BP->GeneratedClass->GetDefaultObject();
		if (Name == TEXT("Dodge")) { SetFloat(CDO, TEXT("PerfectDodgeTimeScale"), .2f); SetFloat(CDO, TEXT("PerfectDodgeSlowDuration"), .35f); }
		else SetFloat(CDO, TEXT("ParryFreezeDuration"), .6f);
		FBlueprintEditorUtils::MarkBlueprintAsModified(BP); FKismetEditorUtilities::CompileBlueprint(BP);
		if (BP->Status == BS_Error || !Save(BP)) return false;
	}
	UE_LOG(LogActionDemo, Display, TEXT("Defense rewards configured; inherited Blueprint graphs contain no legacy time writes.")); return true;
}
}

int32 UADSetupEliteSwordsmanCommandlet::Main(const FString& Params)
{
	using namespace EliteSetup; Changed.Reset();
	if (Params.Contains(TEXT("RebakeOnly"))) return BakeAttacks() ? 0 : 1;
	if (Params.Contains(TEXT("RewardsOnly"))) return ConfigureDefenseRewards() ? 0 : 1;
	auto* Mesh = Load<USkeletalMesh>(Shared + TEXT("Meshes/SK_Mannequin"));
	auto* Template = Load<UADCombatActionData>(Common + TEXT("GAS/DA_Enemy_NormalAttack"));
	if (!Mesh || !Template) return 1;
	if (Params.Contains(TEXT("InspectDefense")))
	{
		for (const FString Name : {TEXT("Dodge"), TEXT("BurstAttack06Hold"), TEXT("BurstSpAttack_2"), TEXT("BurstSpAttack_3"), TEXT("BurstAirSpAttack_2"), TEXT("BurstAirSpAttack_3")})
		{
			auto* BP = Load<UBlueprint>(TEXT("/Game/ActionDemo/Characters/Feixue/GAS/GA_Feixue_") + Name); if (!BP) return 1;
			TArray<UEdGraph*> Graphs; BP->GetAllGraphs(Graphs);
			for (auto* Graph : Graphs) for (UEdGraphNode* N : Graph->Nodes)
			{
				if (auto* Call = Cast<UK2Node_CallFunction>(N)) { UE_LOG(LogActionDemo, Display, TEXT("Elite defense audit %s %s call=%s"), *Name, *Graph->GetName(), *Call->FunctionReference.GetMemberName().ToString()); }
				if (auto* SetNode = Cast<UK2Node_VariableSet>(N)) { UE_LOG(LogActionDemo, Display, TEXT("Elite defense audit %s %s set=%s"), *Name, *Graph->GetName(), *SetNode->VariableReference.GetMemberName().ToString()); }
			}
		}
		return 0;
	}
	if (Params.Contains(TEXT("Inspect")))
	{
		auto* BP = Load<UBlueprint>(Common + TEXT("Blueprints/BP_EnemyCharacter"));
		if (BP && BP->SimpleConstructionScript) for (USCS_Node* N : BP->SimpleConstructionScript->GetAllNodes())
		{
			if (auto* C = Cast<UStaticMeshComponent>(N->ComponentTemplate))
			{
				UE_LOG(LogActionDemo, Display, TEXT("Elite weapon node=%s socket=%s mesh=%s transform=%s bounds=%s"), *N->GetVariableName().ToString(), *N->AttachToName.ToString(), *GetPathNameSafe(C->GetStaticMesh()), *C->GetRelativeTransform().ToString(), C->GetStaticMesh() ? *C->GetStaticMesh()->GetBoundingBox().ToString() : TEXT("None"));
			}
			else if (auto* Skeletal = Cast<USkeletalMeshComponent>(N->ComponentTemplate))
			{
				UE_LOG(LogActionDemo, Display, TEXT("Elite skeletal weapon node=%s socket=%s mesh=%s transform=%s bounds=%s"), *N->GetVariableName().ToString(), *N->AttachToName.ToString(), *GetPathNameSafe(Skeletal->GetSkeletalMeshAsset()), *Skeletal->GetRelativeTransform().ToString(), Skeletal->GetSkeletalMeshAsset() ? *Skeletal->GetSkeletalMeshAsset()->GetBounds().GetBox().ToString() : TEXT("None"));
			}
			else { UE_LOG(LogActionDemo, Display, TEXT("Elite component %s type=%s"), *N->GetVariableName().ToString(), *GetNameSafe(N->ComponentClass)); }
		}
		for (USkeletalMeshSocket* Socket : Mesh->GetSkeleton()->Sockets) if (Socket) UE_LOG(LogActionDemo, Display, TEXT("Elite socket %s bone=%s loc=%s rot=%s"), *Socket->SocketName.ToString(), *Socket->BoneName.ToString(), *Socket->RelativeLocation.ToString(), *Socket->RelativeRotation.ToString());
		for (const auto& N : Template->AttackMontage->Notifies) if (auto* Hit = Cast<UADAnimNotifyState_HitDetection>(N.NotifyStateClass))
			if (Hit->HitProfile) for (const auto& V : Hit->HitProfile->Volumes) UE_LOG(LogActionDemo, Display, TEXT("Elite source volume mode=%d anchor=%s local=%s size=%s"), int32(V.AnchorMode), *V.AnchorName.ToString(), *V.LocalTransform.ToString(), *V.BoxHalfExtent.ToString());
		return 0;
	}
	auto* Config = Copy<UADEnemyConfigData>(Common + TEXT("GAS/DA_EnemyConfig"), Root + TEXT("GAS/DA_EliteSwordsmanConfig"));
	auto* Set = Copy<UADAbilitySet>(Common + TEXT("GAS/DA_CommonMeleeAbilitySet"), Root + TEXT("GAS/DA_EliteSwordsmanAbilitySet"));
	auto* Definition = Copy<UADCharacterDefinition>(Common + TEXT("GAS/DA_CommonMeleeDefinition"), Root + TEXT("GAS/DA_EliteSwordsmanDefinition"));
	if (!Config || !Set || !Definition) return 1;
	Config->Attacks.Reset(); Set->Abilities.RemoveAll([](const auto& A){ return !A.AbilityClass || !A.AbilityClass->IsChildOf(UADGameplayAbility_ReceiveHit::StaticClass()); });
	Set->ActionBindings.RemoveAll([](const auto& A){ return !A.AbilityClass || !A.AbilityClass->IsChildOf(UADGameplayAbility_ReceiveHit::StaticClass()); });
	struct FStrike
	{
		FString Source;
		float Start;
		float End;
	};
	struct FRecipe
	{
		FString Name;
		float Min, Max, Weight, Cooldown, Windup, Recovery;
		TArray<FStrike> Strikes;
	};
	const FString Samurai = TEXT("/Game/ARPG_Samurai/Animations/Anim_ARPGSamurai_");
	const FString Combo = TEXT("/Game/InsaneAirCombo/Animation/");
	// 源序列秒数。只在主挥砍段开窗，首刀之前的准备段仍按招式前摇伸缩。
	// Combo3 最后一段的回旋与下劈共用一次结算。Heavy 第一段只蓄力。
	const TArray<FRecipe> Recipes = {
		{TEXT("Probe"), 100, 220, 35, 1.5f, .40f, .55f, {
			{Shared + TEXT("Animations/Sequences/Anim_ARPGSamurai_Attack_Combo1"), .18f, .38f}}},
		{TEXT("Combo2"), 100, 260, 20, 3, .55f, .80f, {
			{Combo + TEXT("combo02_1"), .27f, .44f}, {Combo + TEXT("combo02_2"), .47f, .66f}}},
		{TEXT("Combo3"), 100, 260, 20, 4, .70f, 1.f, {
			{Combo + TEXT("combo01_1"), .21f, .41f}, {Combo + TEXT("combo01_2"), .22f, .41f},
			{Combo + TEXT("combo01_3"), .08f, .72f}}},
		{TEXT("Heavy"), 100, 280, 15, 5, .85f, 1.20f, {
			{Samurai + TEXT("Attack_Heavy1_Start_Anim"), 0.f, 0.f}, {Samurai + TEXT("Attack_Heavy1"), .135f, .40f}}},
		{TEXT("Dash"), 300, 650, 10, 4, .65f, .90f, {
			{Samurai + TEXT("Attack_Sprint"), .295f, .59f}}}
	};
	for (const auto& R : Recipes)
	{
		const bool bArmor = R.Name == TEXT("Heavy") || R.Name == TEXT("Dash");
		auto* Montage = Asset<UAnimMontage>(Root + TEXT("Animations/Montages/AM_Elite_") + R.Name);
		Montage->SetSkeleton(Mesh->GetSkeleton()); Montage->SetPreviewMesh(Mesh); Montage->SlotAnimTracks.Reset(); Montage->CompositeSections.Reset(); Montage->Notifies.Reset();
		Montage->SlotAnimTracks.AddDefaulted_GetRef().SlotName = TEXT("FullBodySlot");
		float Time = 0, LastHitEnd = 0; UAnimSequence* Last = nullptr;
		for (int32 I = 0; I < R.Strikes.Num(); ++I)
		{
			const FStrike& Strike = R.Strikes[I];
			auto* S = Sequence(Strike.Source, FString::Printf(TEXT("AS_Elite_%s_%d"), *R.Name, I + 1), Mesh); if (!S) return 1; Last = S;
			const float Length = S->GetPlayLength();
			UE_LOG(LogActionDemo, Display, TEXT("Elite %s source %d length=%.3f root=%s"), *R.Name, I, Length, *S->ExtractRootMotionFromRange(0,Length,FAnimExtractContext()).GetTranslation().ToString());
			if (Strike.End == 0.f) { Segment(Montage, S, 0, Length, R.Windup, Time); continue; }
			const float Pre = Strike.Start, StrikeEnd = Strike.End;
			if (Pre <= 0.f || StrikeEnd <= Pre || StrikeEnd >= Length)
			{
				UE_LOG(LogActionDemo, Error, TEXT("Invalid elite strike timing for %s"), *S->GetName());
				return 1;
			}
			Segment(Montage, S, 0, Pre, I == 0 ? FMath::Max(R.Windup, Pre) : Pre, Time);
			const float HitStart = Time;
			Segment(Montage, S, Pre, StrikeEnd, StrikeEnd - Pre, Time); LastHitEnd = Time;
			auto* Profile = Asset<UADHitDetectionProfile>(Root + FString::Printf(TEXT("HitProfiles/HP_Elite_%s_%d"), *R.Name, I + 1));
			// SKM_Sword 的刀刃沿 Weapon_r 局部负 Z；避开剑柄/护手，不沿用角色根部大框。
			Profile->Volumes.Reset(); auto& V = Profile->Volumes.AddDefaulted_GetRef();
			V.AnchorMode = EADHitAnchorMode::MeshBoneOrSocketFollow; V.AnchorName = TEXT("Weapon_r");
			V.Shape = EADHitVolumeShape::Box; V.BoxHalfExtent = FVector(3, 2.65, 60); V.LocalTransform.SetTranslation(FVector(0,0,-75));
			auto* Hit = NewObject<UADAnimNotifyState_HitDetection>(Montage); Hit->HitProfile = Profile;
			Window(Montage, Hit, TEXT("AD Hit Detection"), HitStart, LastHitEnd); Changed.Add(Profile);
			Segment(Montage, S, StrikeEnd, Length, Length - StrikeEnd, Time);
		}
		const float Tail = FMath::Max(0.f, R.Recovery - (Time - LastHitEnd));
		if (Tail > 0) Segment(Montage, Last, FMath::Max(0.f, Last->GetPlayLength() - .001f), Last->GetPlayLength(), Tail + .02f, Time);
		Montage->SetCompositeLength(Time);
		auto& Section = Montage->CompositeSections.AddDefaulted_GetRef(); Section.SectionName = TEXT("Default"); Section.SetTime(0); Section.NextSectionName = NAME_None;
		auto& Finish = Montage->Notifies.AddDefaulted_GetRef(); Finish.Guid = FGuid::NewGuid(); Finish.Notify = NewObject<UADAnimNotify_AttackFinished>(Montage); Finish.NotifyName = TEXT("AD Attack Finished"); Finish.Link(Montage, Time - .01f);
		auto* Action = Copy<UADCombatActionData>(Common + TEXT("GAS/DA_Enemy_NormalAttack"), Root + TEXT("GAS/DA_Elite_") + R.Name); if (!Action) return 1;
		Action->AttackMontage = Montage; Action->AttackPredictionData = nullptr; Action->CancelRules.Reset();
		auto& Rule = Action->CancelRules.AddDefaulted_GetRef(); Rule.TargetAbilityClass = UADGameplayAbility_ReceiveHit::StaticClass(); Rule.bRequiresWindow = false;
		if (bArmor)
		{
			Window(Montage, NewObject<UADAnimNotifyState_AttackArmor>(Montage), TEXT("AD Attack Armor"), 0, LastHitEnd);
			auto* VFX = Asset<UADCombatVFXProfile>(Root + TEXT("GAS/DA_Elite_Tell_") + R.Name); VFX->Events.Reset();
			auto& Event = VFX->Events.AddDefaulted_GetRef(); Event.EventId = *FString(TEXT("Armor.")) .Append(R.Name); Event.EventKind = EADCombatVFXEventKind::Window;
			Event.NiagaraSystem = Load<UNiagaraSystem>(R.Name == TEXT("Heavy") ? TEXT("/Game/ActionDemo/Fx/FXv2/Niagara/NS_Shared_GroundRing") : TEXT("/Game/ActionDemo/Fx/FXv2/Niagara/NS_Shared_FrostSpread"));
			if (!Event.NiagaraSystem) return 1;
			Event.SpawnMode = EADCombatVFXSpawnMode::AtCharacterFeet;
			Event.bAllowTailAfterWindow = false;
			Action->CombatVFXProfile = VFX; auto* Notify = NewObject<UADAnimNotifyState_CombatVFX>(Montage); Notify->EventId = Event.EventId; Notify->PreviewProfile = VFX;
			Window(Montage, Notify, TEXT("AD Combat VFX Window"), 0, LastHitEnd); Changed.Add(VFX);
		}
		Montage->SortNotifies(); Montage->RefreshCacheData(); Changed.Add(Montage); Changed.Add(Action);
		const FString GAPath = Root + TEXT("GAS/GA_Elite_") + R.Name;
		auto* BP = Load<UBlueprint>(GAPath);
		if (!BP) BP = FKismetEditorUtilities::CreateBlueprint(UADGameplayAbility_AttackBase::StaticClass(), CreatePackage(*GAPath), *FPackageName::GetLongPackageAssetName(GAPath), BPTYPE_Normal, UBlueprint::StaticClass(), UBlueprintGeneratedClass::StaticClass());
		if (!BP || !BP->GeneratedClass) return 1;
		auto* GA = CastChecked<UADGameplayAbility_AttackBase>(BP->GeneratedClass->GetDefaultObject());
		GA->AbilityTag = FGameplayTag::RequestGameplayTag(*FString(TEXT("Ability.Enemy.Elite.")).Append(R.Name)); GA->ActionData = Action;
		GA->ActivationConditions.RequiredExactTags.AddTag(FGameplayTag::RequestGameplayTag(TEXT("State.OnGround")));
		FBlueprintEditorUtils::MarkBlueprintAsModified(BP); FKismetEditorUtilities::CompileBlueprint(BP); if (BP->Status == BS_Error) return 1; Changed.Add(BP);
		FADAbilitySetAbility Grant; Grant.AbilityClass = BP->GeneratedClass.Get(); Set->Abilities.Add(Grant);
		FADAbilitySetActionBinding Binding; Binding.ActionTag = GA->AbilityTag; Binding.AbilityClass = BP->GeneratedClass.Get(); Set->ActionBindings.Add(Binding);
		FADEnemyAttackOption Option; Option.ActionTag = GA->AbilityTag; Option.MinDistance=R.Min; Option.MaxDistance=R.Max; Option.Weight=R.Weight; Option.Cooldown=R.Cooldown; Config->Attacks.Add(Option);
	}
	Definition->AbilitySets = {Set}; Definition->CombatStateTree = MakeTree(); if (!Definition->CombatStateTree) return 1;
	auto* Feedback = MakeFeedback(Mesh); if (!Feedback) return 1;
	auto* AnimBP = MakeAnimBP(Mesh, Feedback); if (!AnimBP) return 1;
	auto* EnemyBP = Copy<UBlueprint>(Common + TEXT("Blueprints/BP_EnemyCharacter"), Root + TEXT("Blueprints/BP_EliteSwordsman"));
	if (!EnemyBP || !EnemyBP->GeneratedClass) return 1;
	auto* Enemy = CastChecked<AADEnemyCharacter>(EnemyBP->GeneratedClass->GetDefaultObject());
	// CommonMelee 的 Controller 蓝图预置 ST_Enemy；强敌直接复用原生 Controller，
	// 由 Definition 在占有时装配，避免旧树先启动后再换树的实例数据竞态。
	Enemy->AIControllerClass = AADEnemyAIController::StaticClass();
	SetObject(Enemy, TEXT("EnemyConfig"), Config); SetObject(Enemy, TEXT("CharacterDefinition"), Definition);
	Enemy->GetMesh()->SetAnimInstanceClass(AnimBP->GeneratedClass); Enemy->bUseControllerRotationYaw = false;
	FBlueprintEditorUtils::MarkBlueprintAsModified(EnemyBP); FKismetEditorUtilities::CompileBlueprint(EnemyBP); if (EnemyBP->Status == BS_Error) return 1;
	Changed.Append({Config, Set, Definition, EnemyBP});
	for (auto* Object : Changed) if (!Save(Object)) return 1;
	if (!ConfigureDefenseRewards()) return 1;
	// Finalize every animation/notify/profile before hashing and sampling prediction data.
	if (!BakeAttacks()) return 1;
	UE_LOG(LogActionDemo, Display, TEXT("Elite setup saved %d assets; RHI timing and blade alignment acceptance remains required."), Changed.Num());
	return 0;
}

