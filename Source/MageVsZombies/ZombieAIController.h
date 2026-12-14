#pragma once

#include "CoreMinimal.h"
#include "AIController.h"
#include "BehaviorTree/BTService.h"
#include "BehaviorTree/BTTaskNode.h"
#include "ZombieCharacter.h"
#include "ZombieAIController.generated.h"

UCLASS()
class AZombieAIController : public AAIController
{
	GENERATED_BODY()
protected:
	virtual void OnPossess(APawn* InPawn) override;
};

UCLASS()
class UBTService_ZombieSenses : public UBTService
{
	GENERATED_BODY()
public:
	UBTService_ZombieSenses();
	virtual void TickNode(UBehaviorTreeComponent& Owner, uint8* Memory, float Delta) override;
};

UCLASS()
class UBTTask_ZombieAction : public UBTTaskNode
{
	GENERATED_BODY()
public:
	UBTTask_ZombieAction();

	UPROPERTY(EditAnywhere, Category="Action")
	EZombieState Action = EZombieState::Idle;

	virtual EBTNodeResult::Type ExecuteTask(UBehaviorTreeComponent& Owner, uint8* Memory) override;
	virtual void TickTask(UBehaviorTreeComponent& Owner, uint8* Memory, float Delta) override;
	virtual EBTNodeResult::Type AbortTask(UBehaviorTreeComponent& Owner, uint8* Memory) override;
};
