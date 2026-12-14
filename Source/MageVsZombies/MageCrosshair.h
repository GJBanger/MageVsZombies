#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "MageCrosshair.generated.h"

UCLASS()
class AMageCrosshair : public AHUD
{
	GENERATED_BODY()
public:
	virtual void DrawHUD() override;
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
private:
	UPROPERTY()
	TObjectPtr<class UUserWidget> Overlay;
	FTimerHandle OverlayTimer;
	void CreateOverlay();
	UFUNCTION()
	void OnDefeat(int32 Kills, float Seconds);
	void ShowDefeat();
};
