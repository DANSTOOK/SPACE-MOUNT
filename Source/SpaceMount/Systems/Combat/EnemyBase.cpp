// Space Mount - Systems/Combat

#include "Systems/Combat/EnemyBase.h"

#include "Systems/Combat/HealthComponent.h"
#include "Systems/Inventory/PickupActorBase.h"
#include "Systems/Inventory/ItemDataAsset.h"

#include "Components/CapsuleComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Engine/World.h"
#include "Math/RandomStream.h"

DEFINE_LOG_CATEGORY_STATIC(LogSpaceMountEnemy, Log, All);

AEnemyBase::AEnemyBase()
{
	// Sin Tick: todavia no hay IA, y cuando la haya ira por arbol de
	// comportamiento, no por fotograma.
	PrimaryActorTick.bCanEverTick = false;

	Health = CreateDefaultSubobject<UHealthComponent>(TEXT("Health"));

	// Que el trazo del laser pueda darle: el canal de visibilidad es el que usa
	// el arma, y una capsula que lo ignore seria invulnerable sin decirlo.
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	if (USkeletalMeshComponent* const Malla = GetMesh())
	{
		Malla->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	}
}

void AEnemyBase::BeginPlay()
{
	Super::BeginPlay();

	if (Health != nullptr)
	{
		Health->OnDeath.AddDynamic(this, &AEnemyBase::HandleDeath);
	}
}

void AEnemyBase::HandleDeath(AActor* Killer)
{
	UE_LOG(LogSpaceMountEnemy, Log, TEXT("%s abatido."), *GetNameSafe(this));

	// El botin primero: si el cuerpo se borra antes, el transform del que salen
	// los pickups ya no vale nada.
	DropLoot();

	if (UCharacterMovementComponent* const Mov = GetCharacterMovement())
	{
		Mov->StopMovementImmediately();
		Mov->DisableMovement();
	}

	BP_OnDied(Killer);

	if (CorpseLifeSpan > 0.0f)
	{
		// El cuerpo se queda a la vista un rato y luego se va solo.
		SetLifeSpan(CorpseLifeSpan);
	}
	else
	{
		// Desaparece en el acto: se oculta y pierde la colision ya, para que no
		// siga parando los disparos ni estorbando al pasar.
		SetActorEnableCollision(false);
		SetActorHiddenInGame(true);

		// El Destroy va por LifeSpan y no aqui mismo: estamos dentro del
		// broadcast de OnDeath, y destruirse en mitad de la notificacion deja al
		// resto de suscriptores con un actor muerto en las manos.
		SetLifeSpan(0.01f);
	}
}

void AEnemyBase::DropLoot()
{
	UWorld* const World = GetWorld();
	if (World == nullptr || LootTable.Num() == 0)
	{
		return;
	}

	if (DropPickupClass == nullptr)
	{
		UE_LOG(LogSpaceMountEnemy, Warning,
			TEXT("%s muere con botin pero sin DropPickupClass: no cae nada."), *GetNameSafe(this));
		return;
	}

	FRandomStream Stream(LootSeed != 0 ? LootSeed : FMath::Rand());
	const FVector Centro = GetActorLocation();

	for (const FContainerLootEntry& Entrada : LootTable)
	{
		if (Entrada.Item == nullptr || Stream.FRand() > Entrada.Chance)
		{
			continue;
		}

		const int32 Cantidad = Stream.RandRange(
			FMath::Min(Entrada.MinQuantity, Entrada.MaxQuantity),
			FMath::Max(Entrada.MinQuantity, Entrada.MaxQuantity));
		if (Cantidad <= 0)
		{
			continue;
		}

		// Repartidos en circulo alrededor del cuerpo: apilados en el mismo punto
		// solo se puede coger el de arriba.
		const float Angulo = Stream.FRandRange(0.0f, 2.0f * PI);
		const float Radio = Stream.FRandRange(0.0f, DropSpread);
		const FVector Destino = Centro + FVector(FMath::Cos(Angulo) * Radio, FMath::Sin(Angulo) * Radio, 20.0f);

		FActorSpawnParameters Params;
		Params.Owner = this;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;

		if (APickupActorBase* const Pickup = World->SpawnActor<APickupActorBase>(
			DropPickupClass, FTransform(FRotator::ZeroRotator, Destino), Params))
		{
			Pickup->InitializePickup(Entrada.Item, Cantidad);
		}
	}
}
