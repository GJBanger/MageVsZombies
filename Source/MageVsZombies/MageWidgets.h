#pragma once
#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "MageWidgets.generated.h"

class AMageSessionState;
class AMageVsZombiesCharacter;

UCLASS()
class UMageSpellSlot : public UUserWidget
{
	GENERATED_BODY()
public:
	void Refresh(bool Ice, float Seconds, float Duration);
protected:
	virtual int32 NativePaint(const FPaintArgs&, const FGeometry&, const FSlateRect&, FSlateWindowElementList&, int32, const FWidgetStyle&, bool) const override;
private:
	bool bIce = false;
	float Remaining = 0, Fraction = 0;
};

UCLASS(meta=(ScriptName="MageGameOverWidget"))
class UMageGameOver : public UUserWidget
{
	GENERATED_BODY()
protected:
	virtual void NativeOnInitialized() override;
	virtual int32 NativePaint(const FPaintArgs&, const FGeometry&, const FSlateRect&, FSlateWindowElementList&, int32, const FWidgetStyle&, bool) const override;
	UFUNCTION()
	void Restart();
	UPROPERTY()
	TObjectPtr<class UButton> RestartButton;
};

UCLASS()
class UMageGameHUD : public UUserWidget
{
	GENERATED_BODY()
protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeDestruct() override;
	virtual int32 NativePaint(const FPaintArgs&, const FGeometry&, const FSlateRect&, FSlateWindowElementList&, int32, const FWidgetStyle&, bool) const override;
private:
	UPROPERTY()
	TObjectPtr<UMageSpellSlot> Fire;
	UPROPERTY()
	TObjectPtr<UMageSpellSlot> Ice;
	TWeakObjectPtr<AMageVsZombiesCharacter> Hero;
	TWeakObjectPtr<AMageSessionState> Session;
	FTimerHandle RefreshTimer;
	float HealthFill = 1.f;
	float HealthTarget = 1.f;
	double NoticeUntil = 0, CriticalUntil = 0;
	int32 LastWave = 0;
	FString Notice;
	void Refresh();
	UFUNCTION()
	void HealthChanged(float Current, float Maximum);
	UFUNCTION()
	void WaveChanged(int32 Wave, int32 Alive, int32 Remaining);
};

