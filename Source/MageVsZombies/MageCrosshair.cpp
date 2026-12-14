#include "MageCrosshair.h"
#include "MageWidgets.h"
#include "Animation/AnimMontage.h"
#include "TimerManager.h"
#include "Engine/Canvas.h"
#include "MageVsZombiesCharacter.h"
#include "MageSessionState.h"
#include "Engine/Engine.h"
#include "HAL/IConsoleManager.h"

static TAutoConsoleVariable<int32> ShowSessionStats(
	TEXT("mvz.ShowSessionStats"), 0, TEXT("Show diagnostic session counters."));

void AMageCrosshair::BeginPlay()
{
	Super::BeginPlay();
	CreateOverlay();
}

void AMageCrosshair::CreateOverlay()
{
	auto* State = GetWorld()->GetGameState<AMageSessionState>();
	if (!State || !Cast<AMageVsZombiesCharacter>(GetOwningPawn()))
	{
		GetWorldTimerManager().SetTimer(OverlayTimer, this, &AMageCrosshair::CreateOverlay, .1f);
		return;
	}
	State->OnGameOver.AddUniqueDynamic(this, &AMageCrosshair::OnDefeat);
	if (State->IsGameOver()) { ShowDefeat(); return; }
	if (auto Class = LoadClass<UMageGameHUD>(nullptr, TEXT("/Game/UI/WBP_GameHUD.WBP_GameHUD_C")))
	{
		Overlay = CreateWidget<UMageGameHUD>(PlayerOwner, Class);
		Overlay->AddToPlayerScreen();
		Overlay->SetVisibility(ESlateVisibility::HitTestInvisible);
	}
}

void AMageCrosshair::OnDefeat(int32 Kills, float Seconds)
{
	if (Overlay) Overlay->RemoveFromParent();
	auto* Hero = Cast<AMageVsZombiesCharacter>(GetOwningPawn());
	const auto* Montage = Hero ? Hero->GetCurrentMontage() : nullptr;
	// Death can hold the last pose indefinitely. Reveal the results after the fall.
	const float Delay = Montage ? FMath::Min(2.f, Montage->GetPlayLength() * .85f) : .25f;
	GetWorldTimerManager().SetTimer(OverlayTimer, this, &AMageCrosshair::ShowDefeat, Delay);
}

void AMageCrosshair::ShowDefeat()
{
	if (auto Class = LoadClass<UMageGameOver>(nullptr, TEXT("/Game/UI/WBP_GameOver.WBP_GameOver_C")))
	{
		Overlay = CreateWidget<UMageGameOver>(PlayerOwner, Class);
		Overlay->AddToPlayerScreen(10);
		PlayerOwner->bShowMouseCursor = true;
		PlayerOwner->SetInputMode(FInputModeGameAndUI().SetHideCursorDuringCapture(false));
	}
}

void AMageCrosshair::EndPlay(const EEndPlayReason::Type Reason)
{
	GetWorldTimerManager().ClearTimer(OverlayTimer);
	if (auto* S = GetWorld()->GetGameState<AMageSessionState>())
		S->OnGameOver.RemoveDynamic(this, &AMageCrosshair::OnDefeat);
	if (Overlay) Overlay->RemoveFromParent();
	Super::EndPlay(Reason);
}

void AMageCrosshair::DrawHUD()
{
	Super::DrawHUD();
	const auto* Hero = Cast<AMageVsZombiesCharacter>(GetOwningPawn());
	if (!Canvas || !Hero) return;
	const FVector2D Center(Canvas->SizeX * .5, Canvas->SizeY * .5);
	const auto* Session = GetWorld()->GetGameState<AMageSessionState>();
	if (Session && ShowSessionStats.GetValueOnGameThread() != 0)
	{
		DrawText(FString::Printf(TEXT("HP %.0f   Wave %d   Alive %d   Remaining %d   Kills %d   %.2f s"),
			Hero->CurrentHealth, Session->CurrentWave, Session->AliveZombies, Session->RemainingZombies,
			Session->GetKills(), Session->GetSurvivalTime()), FLinearColor::White, 24.f, Canvas->SizeY*.3f);
	}
	if (Hero->IsDead()) return;
	for (int32 I = 0; I < 4; ++I)
	{
		const FVector2D Axis = FVector2D(1, 0).GetRotated(90.f * I);
		const FVector2D A = Center + Axis * 4;
		const FVector2D B = Center + Axis * 9;
		DrawLine(A.X, A.Y, B.X, B.Y, FLinearColor::Black, 3.f);
		DrawLine(A.X, A.Y, B.X, B.Y, FLinearColor(1.f, .84f, .5f), 1.5f);
	}
}


