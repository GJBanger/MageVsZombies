#include "MageWidgets.h"
#include "MageSessionState.h"
#include "MageVsZombiesCharacter.h"
#include "MageVsZombiesPlayerController.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"
#include "TimerManager.h"

namespace
{
	using V = FVector2D;
	using C = FLinearColor;
	const C Ink(.008f,.009f,.018f,.89f), Gold(.83f,.54f,.22f), Edge(.43f,.27f,.11f,.88f);
	const C Ivory(1.f,.92f,.77f), Muted(.62f,.60f,.55f), Blood(.78f,.026f,.035f);

	FString ClockText(float Time)
	{
		int32 T = FMath::FloorToInt(Time);
		return T >= 3600 ? FString::Printf(TEXT("%02d:%02d:%02d"), T/3600, T/60%60, T%60)
			: FString::Printf(TEXT("%02d:%02d"), T/60, T%60);
	}

	// All drawing uses the widget's DPI-scaled local space.
	struct Painter
	{
		const FGeometry& G;
		FSlateWindowElementList& List;
		int32 L;

		void Box(V P, V Size, C Color)
		{
			if (Size.X <= 0 || Size.Y <= 0) return;
			FSlateDrawElement::MakeBox(List, ++L, G.ToPaintGeometry(FVector2f(Size), FSlateLayoutTransform(FVector2f(P))),
				FCoreStyle::Get().GetBrush("WhiteBrush"), ESlateDrawEffect::None, Color);
		}
		void Path(TArray<V> Points, C Color, float Thickness = 1.6f)
		{
			FSlateDrawElement::MakeLines(List, ++L, G.ToPaintGeometry(), MoveTemp(Points), ESlateDrawEffect::None, Color, true, Thickness);
		}
		void Gem(V P, double R, C Color)
		{
			Path({P-V(0,R),P+V(R,0),P+V(0,R),P-V(R,0),P-V(0,R)}, Color, 2);
		}
		void Text(const FString& Value, V P, int32 Size, C Color, float Align = .5f)
		{
			const auto Font = FCoreStyle::GetDefaultFontStyle("Bold", Size);
			const V Extent = FSlateApplication::Get().GetRenderer()->GetFontMeasureService()->Measure(Value, Font);
			P -= V(Extent.X*Align, Extent.Y*.5);
			FSlateDrawElement::MakeText(List, ++L, G.ToPaintGeometry(FVector2f(Extent), FSlateLayoutTransform(FVector2f(P))),
				Value, Font, ESlateDrawEffect::None, Color);
		}
		void Frame(V P, V Size, C Accent = Edge)
		{
			Box(P, Size, Ink);
			Box(P, V(Size.X,1), Accent);
			Box(P+V(0,Size.Y-1), V(Size.X,1), Accent);
			for (double X : {0.,double(Size.X-1)})
			{
				Box(P+V(X,0), V(1,9), Accent);
				Box(P+V(X,Size.Y-9), V(1,9), Accent);
			}
		}
	};

	void Anchor(UCanvasPanel* Root, UWidget* Widget, V Point, V Offset, V Size)
	{
		auto* Slot = Root->AddChildToCanvas(Widget);
		Slot->SetAnchors(FAnchors(Point.X, Point.Y));
		Slot->SetAlignment(V(.5,.5));
		Slot->SetPosition(Offset);
		Slot->SetSize(Size);
	}
}

void UMageSpellSlot::Refresh(bool IsIce, float Seconds, float Duration)
{
	if (bIce == IsIce && Remaining == Seconds) return;
	bIce = IsIce;
	Remaining = Seconds;
	Fraction = FMath::Clamp(Seconds / FMath::Max(.001f, Duration), 0.f, 1.f);
	if (auto Widget = GetCachedWidget()) Widget->Invalidate(EInvalidateWidgetReason::Paint);
}

int32 UMageSpellSlot::NativePaint(const FPaintArgs&, const FGeometry& G, const FSlateRect&,
	FSlateWindowElementList& List, int32 Layer, const FWidgetStyle&, bool) const
{
	Painter D{G,List,Layer};
	const V Size = G.GetLocalSize(), P(Size.X*.5, 37);
	const C Light = bIce ? C(.15f,.77f,1) : C(1,.34f,.045f);
	const C Base = bIce ? C(.02f,.19f,.50f) : C(.66f,.062f,.007f);
	const bool Ready = Remaining <= 0;
	D.Frame(V::ZeroVector, Size, Ready ? Light : Edge);
	D.Box(V(4,4), V(Size.X-8,66), Base.CopyWithNewOpacity(.28f));
	if (bIce)
	{
		for (int i=0; i<6; ++i)
		{
			const V A = V(0,-25).GetRotated(i*60.);
			const V B = V(-A.Y,A.X)*.25;
			D.Path({P,P+A}, Light, 3);
			D.Path({P+A*.84-B,P+A*.54,P+A*.84+B}, Ivory, 2);
		}
		D.Gem(P,7,Ivory);
	}
	else
	{
		// Nested flame silhouettes and a hot core.
		D.Path({P+V(-8,18),P+V(-16,7),P+V(-15,-6),P+V(-9,0),P+V(1,-23),P+V(12,-5),P+V(16,6),P+V(9,18),P+V(0,21),P+V(-8,18)}, Base, 7);
		D.Path({P+V(0,21),P+V(-12,10),P+V(-10,1),P+V(-5,5),P+V(2,-16),P+V(12,5),P+V(8,16),P+V(0,21)}, Light, 4);
		D.Path({P+V(0,17),P+V(-4,10),P+V(2,0),P+V(5,11),P+V(0,17)}, Ivory, 3);
	}
	if (!Ready)
	{
		D.Box(V(3,3), V(Size.X-6,68), C(0,0,.01f,.77f));
		D.Text(FString::Printf(TEXT("%.1f"),FMath::CeilToFloat(Remaining*10.f)/10.f), P, 21, Ivory);
	}
	D.Box(V(4,71), V((Size.X-8)*(1-Fraction),3), Light);
	D.Text(bIce ? TEXT("RMB") : TEXT("LMB"), V(P.X,89), 13, Ready ? Ivory : Muted);
	if (Ready) D.Gem(V(P.X,0),4,Gold);
	return D.L;
}

void UMageGameHUD::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	Hero = Cast<AMageVsZombiesCharacter>(GetOwningPlayerPawn());
	Session = GetWorld()->GetGameState<AMageSessionState>();
	auto* Root = Cast<UCanvasPanel>(WidgetTree->RootWidget);
	auto SlotClass = LoadClass<UMageSpellSlot>(nullptr,TEXT("/Game/UI/WBP_SpellSlot.WBP_SpellSlot_C"));
	if (!ensure(Root && SlotClass && Hero.IsValid() && Session.IsValid())) return;
	Fire = CreateWidget<UMageSpellSlot>(GetOwningPlayer(),SlotClass);
	Ice = CreateWidget<UMageSpellSlot>(GetOwningPlayer(),SlotClass);
	Anchor(Root,Fire,V(.5,1),V(-53,-83),V(88,105));
	Anchor(Root,Ice,V(.5,1),V(53,-83),V(88,105));
	Hero->OnHealthChanged.AddDynamic(this,&UMageGameHUD::HealthChanged);
	Session->OnWaveChanged.AddDynamic(this,&UMageGameHUD::WaveChanged);
	HealthTarget = HealthFill = Hero->CurrentHealth / Hero->MaxHealth;
	Refresh();
	GetWorld()->GetTimerManager().SetTimer(RefreshTimer,this,&UMageGameHUD::Refresh,.05f,true);
}

void UMageGameHUD::NativeDestruct()
{
	if (Hero.IsValid()) Hero->OnHealthChanged.RemoveDynamic(this,&UMageGameHUD::HealthChanged);
	if (Session.IsValid()) Session->OnWaveChanged.RemoveDynamic(this,&UMageGameHUD::WaveChanged);
	if (GetWorld()) GetWorld()->GetTimerManager().ClearTimer(RefreshTimer);
	Super::NativeDestruct();
}

void UMageGameHUD::HealthChanged(float Current, float Maximum)
{
	HealthTarget = Current / Maximum;
	if (HealthTarget > .25f) CriticalUntil = 0;
	if (Current > 0 && Current <= Maximum*.25f && CriticalUntil == 0)
		CriticalUntil = GetWorld()->GetTimeSeconds()+2.3;
}

void UMageGameHUD::WaveChanged(int32 Wave, int32 Alive, int32 Remaining)
{
	if (Wave != LastWave) Notice = FString::Printf(TEXT("WAVE  %d  BEGINS"), Wave);
	else if (!Remaining) Notice = TEXT("WAVE CLEARED");
	else return;
	LastWave = Wave;
	NoticeUntil = GetWorld()->GetTimeSeconds()+1.65;
}

void UMageGameHUD::Refresh()
{
	if (!Hero.IsValid() || !Session.IsValid()) return;
	HealthFill = FMath::FInterpTo(HealthFill, HealthTarget, .05f, 7.f);
	Fire->Refresh(false,Hero->SpellTimeLeft(false),Hero->SpellCooldown(false));
	Ice->Refresh(true,Hero->SpellTimeLeft(true),Hero->SpellCooldown(true));
	if (auto Widget = GetCachedWidget()) Widget->Invalidate(EInvalidateWidgetReason::Paint);
}

int32 UMageGameHUD::NativePaint(const FPaintArgs&, const FGeometry& G, const FSlateRect&,
	FSlateWindowElementList& List, int32 Layer, const FWidgetStyle&, bool) const
{
	if (!Hero.IsValid() || !Session.IsValid()) return Layer;
	Painter D{G,List,Layer};
	const double W = G.GetLocalSize().X, X = W*.5;
	const double Pad = W < 1100 ? 14 : 32;
	const double Side = FMath::Min(300.,W*.30-Pad);
	const double Mid = FMath::Min(266.,W*.35);
	const float Wait = Session->GetTimeUntilNextWave();
	const double Now = GetWorld()->GetTimeSeconds();
	const bool Low = Hero->CurrentHealth <= Hero->MaxHealth*.25;
	D.Frame(V(Pad,28), V(Side,74), Low ? Blood : Edge);
	D.Gem(V(Pad+23,53),9,Blood);
	D.Box(V(Pad+21,48),V(4,10),Ivory);
	D.Box(V(Pad+18,51),V(10,4),Ivory);
	if (Side>218) D.Text(TEXT("HEALTH"), V(Pad+43,52),12,Gold,0);
	D.Text(FString::Printf(TEXT("%.0f / %.0f"), Hero->CurrentHealth, Hero->MaxHealth), V(Pad+Side-16,52),15,Ivory,1);
	D.Box(V(Pad+16,73),V(Side-32,13),C(.095f,.012f,.02f));
	D.Box(V(Pad+16,73),V((Side-32)*HealthFill,13),Blood);
	D.Box(V(Pad+16,73),V((Side-32)*HealthFill,2),C(1,.17f,.08f));
	if (Session->CurrentWave || Wait>0)
	{
		D.Frame(V(X-Mid*.5,19),V(Mid,85));
		D.Gem(V(X-Mid*.5,61),6,Gold);
		D.Gem(V(X+Mid*.5,61),6,Gold);
		D.Text(FString::Printf(TEXT("WAVE   %02d"),Session->CurrentWave + (Wait>0)),V(X,45),20,Gold);
		D.Text(Wait>0 ? FString::Printf(TEXT("Starts in  %d s"),FMath::CeilToInt(Wait)) :
			FString::Printf(TEXT("%d  remaining"),Session->RemainingZombies),V(X,80),14,Ivory);
	}
	const double Right = W-Pad-Side;
	D.Frame(V(Right,28),V(Side,74));
	D.Text(TEXT("KILLS"),V(Right+Side*.23,49),11,Gold);
	D.Text(TEXT("SURVIVAL"),V(Right+Side*.73,49),11,Gold);
	D.Box(V(Right+Side*.46,43),V(1,43),Edge);
	D.Text(FString::FromInt(Session->GetTotalKills()),V(Right+Side*.23,76),17,Ivory);
	D.Text(ClockText(Session->GetSurvivalTime()),V(Right+Side*.73,76),Side<230?13:17,Ivory);

	const bool Critical = CriticalUntil > Now;
	if (Critical || NoticeUntil>Now || (Wait>0 && Wait<=3))
	{
		const C Tint = Critical ? C(1,.24f,.14f) : Gold;
		D.Frame(V(X-145,122),V(290,39),Critical ? Blood : Edge);
		D.Text(Critical ? TEXT("LOW HEALTH") : NoticeUntil>Now ? Notice : TEXT("PREPARE FOR BATTLE"), V(X,141),14,Tint);
	}
	return D.L;
}

void UMageGameOver::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	auto* Root = Cast<UCanvasPanel>(WidgetTree->RootWidget);
	if (!ensure(Root)) return;
	RestartButton = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("RestartButton"));
	Anchor(Root,RestartButton,V(.5,.5),V(0,89),V(246,57));
	RestartButton->SetBackgroundColor(C::Transparent);
	RestartButton->OnClicked.AddDynamic(this,&UMageGameOver::Restart);
}

void UMageGameOver::Restart()
{
	if (auto* PC = Cast<AMageVsZombiesPlayerController>(GetOwningPlayer()))
		PC->RestartAfterDeath();
}

int32 UMageGameOver::NativePaint(const FPaintArgs&, const FGeometry& G, const FSlateRect&,
	FSlateWindowElementList& List, int32 Layer, const FWidgetStyle&, bool) const
{
	auto* S = GetWorld()->GetGameState<AMageSessionState>();
	if (!S) return Layer;
	Painter D{G,List,Layer};
	const V Size = G.GetLocalSize(), P = Size*.5;
	D.Box(V::ZeroVector,Size,C(.002f,.003f,.009f,.65f));
	D.Frame(P-V(314,205),V(628,410));
	D.Gem(P-V(0,205),10,Gold);
	D.Gem(P+V(0,205),10,Gold);
	D.Text(TEXT("GAME OVER"),P-V(0,127),43,Ivory);
	D.Box(P-V(232,75),V(464,1),Edge);
	D.Gem(P-V(0,75),5,Gold);
	auto Stat = [&](double X, const FString& Label, const FString& Value)
	{
		D.Text(Label,P+V(X,-35),13,Gold);
		D.Text(Value,P+V(X,4),22,Ivory);
	};
	Stat(-176,TEXT("SURVIVAL"), ClockText(S->GetSurvivalTime()));
	Stat(0,TEXT("KILLS"),FString::FromInt(S->GetTotalKills()));
	Stat(176,TEXT("WAVE"),FString::FromInt(S->CurrentWave));
	const bool Hover = RestartButton && RestartButton->IsHovered();
	D.Box(P+V(-123,60.5),V(246,57),Hover ? Ivory : Gold);
	D.Text(TEXT("Restart"),P+V(0,89),18,Ink);
	D.Text(TEXT("Press R to Restart"),P+V(0,151),14,Muted);
	return D.L;
}
