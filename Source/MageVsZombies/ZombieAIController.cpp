#include "ZombieAIController.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "BehaviorTree/BehaviorTreeComponent.h"
#include "MageVsZombiesCharacter.h"
#include "Kismet/GameplayStatics.h"

namespace
{
	AZombieCharacter* ZombieFor(UBehaviorTreeComponent& Owner)
	{
		auto* AI = Owner.GetAIOwner();
		return AI ? Cast<AZombieCharacter>(AI->GetPawn()) : nullptr;
	}
}

void AZombieAIController::OnPossess(APawn* InPawn)
{
	Super::OnPossess(InPawn);
	auto* Zombie = Cast<AZombieCharacter>(InPawn);
	if (Zombie && !Zombie->IsDisabled() && Zombie->BehaviorTree)
		RunBehaviorTree(Zombie->BehaviorTree);
}

UBTService_ZombieSenses::UBTService_ZombieSenses()
{
	NodeName = TEXT("Sense hero and update ranges");
	Interval = 0.08f;
	RandomDeviation = 0.f;
	bCallTickOnSearchStart = true;
	bNotifyTick = true;
}

void UBTService_ZombieSenses::TickNode(UBehaviorTreeComponent& Owner, uint8* Memory, float Delta)
{
	Super::TickNode(Owner, Memory, Delta);
	auto* Z = ZombieFor(Owner);
	auto* BB = Owner.GetBlackboardComponent();
	if (!Z || !BB || Z->IsDisabled()) return;
	auto* Hero = Cast<AMageVsZombiesCharacter>(UGameplayStatics::GetPlayerCharacter(Z, 0));
	const float Distance = Hero ? Z->GetDistanceTo(Hero) : MAX_flt;
	const bool bDetected = Hero && !Hero->IsDead() && (Z->IsAlert() || Distance <= Z->DetectionRadius);
	const bool bVisible = bDetected && Owner.GetAIOwner()->LineOfSightTo(Hero);
	BB->SetValueAsObject("Target", bDetected ? Hero : nullptr);
	BB->SetValueAsBool("InReach", bVisible && Distance <= Z->AttackRadius);
	BB->SetValueAsBool("ShouldRoar", bDetected && ((Z->State == EZombieState::Roar && Z->IsPlayingAction())
		|| (!Z->HasRoared() && Distance <= Z->RoarRadius)));
	BB->SetValueAsBool("Enraged", bDetected && Z->IsEnraged());
}

UBTTask_ZombieAction::UBTTask_ZombieAction()
{
	bNotifyTick = true;
}

EBTNodeResult::Type UBTTask_ZombieAction::ExecuteTask(UBehaviorTreeComponent& Owner, uint8* Memory)
{
	auto* Z = ZombieFor(Owner);
	if (!Z || Z->IsDisabled()) return EBTNodeResult::Failed;
	if (Action == EZombieState::Attack || Action == EZombieState::Roar)
	{
		auto* Hero = Cast<AMageVsZombiesCharacter>(Owner.GetBlackboardComponent()->GetValueAsObject("Target"));
		if (!Hero || Hero->IsDead() || (Action == EZombieState::Roar && Z->HasRoared()))
			return EBTNodeResult::Failed;
		if (Action == EZombieState::Roar || Z->CanStrike()) Z->BeginAction(Action, Hero);
		return EBTNodeResult::InProgress;
	}
	Z->SetState(Action);
	return Action == EZombieState::Idle ? EBTNodeResult::InProgress : EBTNodeResult::Succeeded;
}

void UBTTask_ZombieAction::TickTask(UBehaviorTreeComponent& Owner, uint8* Memory, float Delta)
{
	auto* Z = ZombieFor(Owner);
	if (!Z || Z->IsDisabled())
	{
		FinishLatentTask(Owner, EBTNodeResult::Failed);
		return;
	}
	if (Action == EZombieState::Idle || Z->IsPlayingAction()) return;
	if (Action == EZombieState::Attack && !Z->CanStrike()) return;
	Z->SetHitWindow(false);
	FinishLatentTask(Owner, EBTNodeResult::Succeeded);
}

EBTNodeResult::Type UBTTask_ZombieAction::AbortTask(UBehaviorTreeComponent& Owner, uint8* Memory)
{
	if (auto* Z = ZombieFor(Owner)) Z->InterruptAction();
	return EBTNodeResult::Aborted;
}
