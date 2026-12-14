#include "MageAudio.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"

void UMageAudio::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	if (!GetWorld()->IsGameWorld() || GetWorld()->GetNetMode() == NM_DedicatedServer) return;

	const TCHAR* Names[] = { TEXT("Roar"), TEXT("Claw"), TEXT("Impact"), TEXT("Fire"), TEXT("Blast"),
		TEXT("Ice"), TEXT("Wave"), TEXT("Death"), TEXT("Courtyard") };
	static_assert(UE_ARRAY_COUNT(Names) == int32(EMageSound::Count));
	for (auto Name : Names)
	{
		const FString Path = FString::Printf(TEXT("/Game/Audio/%s.%s"), Name, Name);
		Sounds.Add(LoadObject<USoundBase>(nullptr, *Path));
	}
}

void UMageAudio::Play(const AActor* Source, EMageSound Event, USoundBase* Override)
{
	auto* Bank = Source->GetWorld()->GetSubsystem<UMageAudio>();
	if (!Bank || !Bank->Sounds.IsValidIndex(int32(Event))) return;
	USoundBase* Sound = Override ? Override : Bank->Sounds[int32(Event)].Get();
	if (!Sound) return;
	if (Event == EMageSound::Courtyard)
	{
		// A looping wave needs a component. Keep it scoped to the current world.
		UGameplayStatics::SpawnSound2D(Source, Sound, 1.f, 1.f, 0.f, nullptr, false, true);
	}
	else if (Event == EMageSound::Roar || Event == EMageSound::Claw || Event == EMageSound::Blast)
		UGameplayStatics::PlaySoundAtLocation(Source, Sound, Source->GetActorLocation(), 1.f, FMath::FRandRange(.94f, 1.06f));
	else
		UGameplayStatics::PlaySound2D(Source, Sound);
}
