#include "Core/SpaceMountGameModeBase.h"
#include "Core/CelestialBodyDataAsset.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/WorldSettings.h"
#include "Engine/World.h"
#include "GameFramework/PhysicsVolume.h"

ASpaceMountGameModeBase::ASpaceMountGameModeBase()
{
	// Sin Tick: la gravedad se aplica por evento, al arrancar y al entrar un peon.
	PrimaryActorTick.bCanEverTick = false;
}

UCelestialBodyDataAsset* ASpaceMountGameModeBase::GetCelestialBody() const
{
	return CelestialBody;
}

float ASpaceMountGameModeBase::GetSurfaceGravity() const
{
	return CelestialBody ? CelestialBody->GravityMetersPerSecondSquared : 9.81f;
}

void ASpaceMountGameModeBase::BeginPlay()
{
	Super::BeginPlay();

	ApplyWorldGravity();

	if (CelestialBody)
	{
		OnCelestialBodyApplied.Broadcast(CelestialBody);
	}
}

void ASpaceMountGameModeBase::ApplyWorldGravity() const
{
	if (!CelestialBody)
	{
		return;
	}

	if (AWorldSettings* Settings = GetWorldSettings())
	{
		// bGlobalGravitySet obliga al motor a usar nuestro valor en vez del
		// de la configuracion del proyecto; sin el, GlobalGravityZ se ignora.
		Settings->bGlobalGravitySet = true;
		Settings->GlobalGravityZ = CelestialBody->GetWorldGravityZ();
	}
}

void ASpaceMountGameModeBase::HandleStartingNewPlayer_Implementation(APlayerController* NewPlayer)
{
	// Super spawnea el peon; despues ya hay algo a lo que aplicarle los ajustes.
	Super::HandleStartingNewPlayer_Implementation(NewPlayer);

	if (NewPlayer)
	{
		ApplyCelestialBodyToPawn(NewPlayer->GetPawn());
	}
}

void ASpaceMountGameModeBase::ApplyCelestialBodyToPawn(APawn* Pawn) const
{
	if (!CelestialBody || !Pawn)
	{
		return;
	}

	ACharacter* Character = Cast<ACharacter>(Pawn);
	if (!Character)
	{
		return;
	}

	UCharacterMovementComponent* Movement = Character->GetCharacterMovement();
	if (!Movement)
	{
		return;
	}

	// GravityScale se queda en 1: la gravedad real ya esta en WorldSettings.
	// Tocar las dos a la vez multiplicaria el efecto y haria el ajuste opaco.
	Movement->GravityScale = 1.0f;
	Movement->JumpZVelocity = CelestialBody->JumpZVelocity;
	Movement->AirControl = CelestialBody->AirControl;
	Movement->BrakingDecelerationFalling = CelestialBody->BrakingDecelerationFalling;

	// El volumen de fisica es del mundo, no del componente: se pide, no se accede como miembro.
	// Ojo, se comparte: tocarlo afecta a todo lo que caiga dentro, no solo al peon.
	if (CelestialBody->TerminalVelocity > 0.0f)
	{
		if (APhysicsVolume* Volume = Movement->GetPhysicsVolume())
		{
			Volume->TerminalVelocity = CelestialBody->TerminalVelocity;
		}
	}
}
