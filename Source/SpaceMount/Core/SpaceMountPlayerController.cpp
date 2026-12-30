// Space Mount - Core

#include "Core/SpaceMountPlayerController.h"

#include "Systems/Combat/HealthComponent.h"
#include "Systems/Inventory/InventoryComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerStart.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "TimerManager.h"


ASpaceMountPlayerController::ASpaceMountPlayerController()
{
	// OJO: aqui NO se apaga el Tick. La regla del proyecto prohibe Tick para
	// logica de inventario, danyo o crafteo, pero APlayerController lo usa
	// para procesar el input: PlayerTick es lo que lee el raton y el teclado.
	// Con bCanEverTick = false el personaje se queda clavado y la camara no
	// gira, sin un solo aviso. Costo una partida entera.
	//
	// La muerte y la vuelta no usan el Tick igualmente: una es un evento del
	// UHealthComponent y la otra un temporizador.
}

void ASpaceMountPlayerController::OnPossess(APawn* InPawn)
{
	Super::OnPossess(InPawn);

	if (InPawn == nullptr)
	{
		return;
	}

	// Suscribirse aqui, y no en BeginPlay, porque el peon puede cambiar: el
	// controlador vive mas que el cuerpo que lleva.
	Vida = InPawn->FindComponentByClass<UHealthComponent>();
	if (Vida != nullptr && !Vida->OnDeath.IsAlreadyBound(this, &ASpaceMountPlayerController::AlMorir))
	{
		Vida->OnDeath.AddDynamic(this, &ASpaceMountPlayerController::AlMorir);
	}
}

void ASpaceMountPlayerController::OnUnPossess()
{
	if (Vida != nullptr)
	{
		Vida->OnDeath.RemoveDynamic(this, &ASpaceMountPlayerController::AlMorir);
		Vida = nullptr;
	}

	Super::OnUnPossess();
}

void ASpaceMountPlayerController::AlMorir(AActor* Matador)
{
	if (bMuerto)
	{
		return;
	}

	bMuerto = true;

	APawn* const Peon = GetPawn();
	if (Peon != nullptr)
	{
		DisableInput(this);

		if (ACharacter* const Pj = Cast<ACharacter>(Peon))
		{
			// Parar el movimiento, no desactivar el componente: desactivarlo
			// deja al personaje flotando donde murio en vez de caer.
			if (UCharacterMovementComponent* const Mov = Pj->GetCharacterMovement())
			{
				Mov->StopMovementImmediately();
				Mov->DisableMovement();
			}

			// La capsula deja de bloquear la visibilidad: un cadaver no tiene
			// que seguir parando los laseres de los que te mataron.
			if (UCapsuleComponent* const Capsula = Pj->GetCapsuleComponent())
			{
				Capsula->SetCollisionResponseToChannel(ECC_Visibility, ECR_Ignore);
			}
		}
	}

	OnPlayerDied.Broadcast(Matador);

	UWorld* const Mundo = GetWorld();
	if (Mundo != nullptr)
	{
		Mundo->GetTimerManager().SetTimer(RelojReaparicion, this,
			&ASpaceMountPlayerController::Reaparecer, FMath::Max(RespawnDelay, 0.01f), false);
	}
}

void ASpaceMountPlayerController::Reaparecer()
{
	if (UWorld* const Mundo = GetWorld())
	{
		Mundo->GetTimerManager().ClearTimer(RelojReaparicion);
	}

	APawn* const Peon = GetPawn();
	if (Peon == nullptr)
	{
		return;
	}

	// Se reaprovecha el MISMO peon en vez de destruirlo y generar otro: es el
	// que lleva el inventario, el equipo y la barra rapida. Generar uno nuevo
	// vaciaria la mochila en cada muerte, que en greybox significa volver a
	// recoger veinte objetos antes de poder probar lo que fallaba.
	const FTransform Salida = BuscarSalida();
	Peon->SetActorLocationAndRotation(Salida.GetLocation(), Salida.GetRotation(), false, nullptr,
		ETeleportType::TeleportPhysics);
	SetControlRotation(Salida.GetRotation().Rotator());

	if (ACharacter* const Pj = Cast<ACharacter>(Peon))
	{
		if (UCharacterMovementComponent* const Mov = Pj->GetCharacterMovement())
		{
			Mov->SetMovementMode(MOVE_Walking);
		}

		if (UCapsuleComponent* const Capsula = Pj->GetCapsuleComponent())
		{
			Capsula->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
		}
	}

	// Reaparecer tiene que devolver el peon ENTERO a jugable, y la colision es
	// parte de eso: un jugador sin colision atraviesa el suelo y, sobre todo,
	// no se le puede disparar. Volver a encenderla no cuesta nada si ya estaba,
	// y evita que una muerte deje al jugador invulnerable sin un solo aviso.
	Peon->SetActorEnableCollision(true);

	if (bLoseInventoryOnDeath)
	{
		if (UInventoryComponent* const Mochila = Peon->FindComponentByClass<UInventoryComponent>())
		{
			// No hay ClearInventory: se vacia casilla a casilla con DropSlot, que
			// devuelve lo que habia y nosotros descartamos.
			FInventorySlot Fuera;
			for (int32 i = 0; i < Mochila->GetNumSlots(); ++i)
			{
				Mochila->DropSlot(i, Fuera);
			}
		}
	}

	if (Vida != nullptr)
	{
		// ResetHealth emite OnHealthChanged, asi que la barra se repinta sola.
		Vida->ResetHealth();
	}

	EnableInput(this);
	bMuerto = false;
	OnPlayerRespawned.Broadcast();
}

FTransform ASpaceMountPlayerController::BuscarSalida() const
{
	const UWorld* const Mundo = GetWorld();
	if (Mundo != nullptr)
	{
		for (TActorIterator<APlayerStart> It(const_cast<UWorld*>(Mundo)); It; ++It)
		{
			return It->GetActorTransform();
		}
	}

	// Sin PlayerStart, al origen y un poco por encima del suelo: mejor
	// reaparecer en un sitio raro que no reaparecer.
	return FTransform(FRotator::ZeroRotator, FVector(0.0f, 0.0f, 150.0f));
}
