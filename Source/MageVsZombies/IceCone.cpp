#include "IceCone.h"
#include "MageVsZombiesCharacter.h"
#include "ZombieCharacter.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace
{
	constexpr float WaveLifetime = .65f;
	constexpr int32 RimCount = 64;
	constexpr int32 RayCount = 120;
}

void UAnimNotify_ReleaseIce::Notify(USkeletalMeshComponent* Mesh, UAnimSequenceBase*, const FAnimNotifyEventReference&)
{
	if (auto* Caster = Cast<AMageVsZombiesCharacter>(Mesh->GetOwner()))
		Caster->ReleaseIce();
}

AIceCone::AIceCone()
{
	PrimaryActorTick.bCanEverTick = true;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Origin")));
	Wave = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Wave"));
	Shards = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Crystals"));
	for (auto* Layer : {Wave.Get(), Shards.Get()})
	{
		Layer->SetupAttachment(RootComponent);
		Layer->SetMobility(EComponentMobility::Movable);
		Layer->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Layer->SetCollisionResponseToAllChannels(ECR_Ignore);
		Layer->SetGenerateOverlapEvents(false);
		Layer->SetCanEverAffectNavigation(false);
		Layer->SetCastShadow(false);
	}
	Light = CreateDefaultSubobject<UPointLightComponent>(TEXT("IceLight"));
	Light->SetupAttachment(RootComponent);
	Light->SetCastShadows(false);
	Light->SetLightColor(FLinearColor(.07f, .52f, 1.f));
}

// A pawn cannot shield another pawn. Geometry clips the visual rays and hits alike.
float AIceCone::TraceLimit(const FVector& Direction) const
{
	FCollisionQueryParams Query(SCENE_QUERY_STAT(IceCover), false, GetOwner());
	FCollisionResponseParams Cover;
	Cover.CollisionResponse.SetResponse(ECC_Pawn, ECR_Ignore);
	FHitResult Hit;
	const FVector Origin = GetActorLocation();
	return GetWorld()->LineTraceSingleByChannel(Hit, Origin, Origin + Direction * IceRange,
		ECC_Visibility, Query, Cover) ? Hit.Distance : IceRange;
}

void AIceCone::ApplyCone(UMaterialInterface* Frost)
{
	const FVector Origin = GetActorLocation();
	const FVector Axis = GetActorForwardVector();
	const double MinDot = FMath::Cos(FMath::DegreesToRadians(IceHalfAngle));
	TArray<FOverlapResult> Hits;
	GetWorld()->OverlapMultiByObjectType(Hits, Origin, FQuat::Identity, FCollisionObjectQueryParams(ECC_Pawn),
		FCollisionShape::MakeSphere(IceRange), FCollisionQueryParams(SCENE_QUERY_STAT(IceCone), false, GetOwner()));
	TSet<AZombieCharacter*> Seen;
	for (const auto& Hit : Hits)
	{
		auto* Zombie = Cast<AZombieCharacter>(Hit.GetActor());
		if (!Zombie || Zombie->Health <= 0 || Seen.Contains(Zombie)) continue;
		Seen.Add(Zombie);
		const FVector Delta = Zombie->GetActorLocation() - Origin;
		const double Distance = Delta.Size();
		if (Distance > IceRange || Distance < UE_SMALL_NUMBER) continue;
		const FVector Direction = Delta / Distance;
		if (FVector::DotProduct(Direction, Axis) < MinDot || Distance > TraceLimit(Direction)) continue;
		Zombie->ReceiveIce(IceDamage, Frost, GetInstigatorController(), this);
	}
}

void AIceCone::BeginPlay()
{
	Super::BeginPlay();
	SetLifeSpan(WaveLifetime);
	auto Tint = [this](const FLinearColor& Color)
	{
		auto* Material = UMaterialInstanceDynamic::Create(IceMaterial, this);
		Material->SetVectorParameterValue(TEXT("IceTint"), Color);
		return Material;
	};
	const bool bVisual = IceMaterial && GetNetMode() != NM_DedicatedServer;
	ApplyCone(bVisual ? IceMaterial.Get() : nullptr);
	if (!bVisual || !GlowShape || !CrystalShape) return;

	for (auto* Layer : {Wave.Get(), Shards.Get()})
	{
		Layer->SetHiddenInGame(false);
		Layer->SetVisibility(true);
		Layer->bDisallowNanite = true;
	}
	Wave->SetStaticMesh(GlowShape);
	Shards->SetStaticMesh(CrystalShape);
	Wave->SetMaterial(0, Tint(FLinearColor(.035f, .65f, 2.5f)));
	Shards->SetMaterial(0, Tint(FLinearColor(1.1f, 6.f, 11.f)));
	Light->SetAttenuationRadius(IceRange * .85f);
	LightLimit = TraceLimit(GetActorForwardVector());
	const float HalfAngle = FMath::DegreesToRadians(IceHalfAngle);
	// A bright leading rim and a spiral of crystals inside the spherical sector.
	for (int32 I = 0; I < RayCount; ++I)
	{
		const bool bRim = I < RimCount;
		const float Phi = bRim ? 2 * PI * I / RimCount : 2.39996f * I;
		const float Theta = bRim ? HalfAngle : HalfAngle * FMath::Sqrt((I - RimCount + .5f) / (RayCount - RimCount));
		const FVector Local(FMath::Cos(Theta), FMath::Sin(Theta) * FMath::Cos(Phi), FMath::Sin(Theta) * FMath::Sin(Phi));
		Rays.Add({Local, TraceLimit(GetActorQuat().RotateVector(Local))});
		Wave->AddInstance(FTransform::Identity);
		Shards->AddInstance(FTransform::Identity);
	}
	UpdateWave();
}

void AIceCone::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Age += DeltaSeconds;
	if (!Rays.IsEmpty()) UpdateWave();
}

void AIceCone::UpdateWave()
{
	const float T = FMath::Min(1.f, Age / WaveLifetime);
	const float Front = IceRange * FMath::Min(1.f, .08f + 1.65f * T);
	const float Fade = FMath::Clamp((1.f - T) * 2.2f, 0.f, 1.f);
	Light->SetIntensity(62000.f * FMath::Square(1.f - T));
	Light->SetRelativeLocation(FVector(FMath::Min(Front * .65f, LightLimit), 0, 0));
	for (int32 I = 0; I < Rays.Num(); ++I)
	{
		const FRay& Ray = Rays[I];
		const float Seed = FMath::Frac(I * .618034f);
		const bool bRim = I < RimCount;
		const float End = FMath::Min(Front * (bRim ? 1.f : .45f + Seed * .55f), Ray.Limit);
		const float Width = (bRim ? 10.f : 6.f + Seed * 5.f) * Fade;
		const float Length = FMath::Min(End * .46f, (bRim ? 35.f : 90.f) * Fade);
		// Stretch rim elements along the tangent so the front reads as a continuous arc.
		const FVector Tangent = FVector::CrossProduct(FVector::ForwardVector, Ray.Direction);
		const FQuat Orientation = FRotationMatrix::MakeFromXY(Ray.Direction, Tangent).ToQuat();
		const float Span = bRim ? FMath::Max(Width, 2.f * PI * End * Tangent.Size() / RimCount * 1.15f) : Width;
		const FTransform Mist(Orientation, Ray.Direction * (End - Length), FVector(Length, Span, Width) / 50.f);
		Wave->UpdateInstanceTransform(I, Mist, false, false, true);

		const float Size = FMath::Min(End, (18.f + Seed * 56.f) * Fade);
		const FVector Center = Ray.Direction * (End - Size * .5f);
		const FTransform Ice(FRotationMatrix::MakeFromZ(Ray.Direction).ToQuat(), Center, FVector(.18f, .18f, 1.f) * Size / 100.f);
		Shards->UpdateInstanceTransform(I, Ice, false, false, true);
	}
	Wave->MarkRenderInstancesDirty();
	Shards->MarkRenderInstancesDirty();
}
