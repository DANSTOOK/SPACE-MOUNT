// Space Mount - Systems/Movement

#include "JetpackDashComponent.h"

#include "Systems/Combat/AimCameraComponent.h"

#include "Components/PointLightComponent.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Controller.h"
#include "TimerManager.h"

UJetpackDashComponent::UJetpackDashComponent()
{
	PrimaryComponentTick.bCanEverTick = false;

	// El fogonazo se crea aqui y no al esquivar: generar componentes en
	// caliente cuesta, y una luz apagada no pinta nada. Es el mismo patron que
	// usa AWeaponBase con las luces del disparo.
	Fogonazo = CreateDefaultSubobject<UPointLightComponent>(TEXT("FogonazoMochila"));
	if (Fogonazo != nullptr)
	{
		Fogonazo->SetVisibility(false);
		Fogonazo->SetCastShadows(false);
		Fogonazo->bUseInverseSquaredFalloff = false;
	}
}

void UJetpackDashComponent::BeginPlay()
{
	Super::BeginPlay();

	// Un BeginPlay puede correr dos veces sobre el mismo actor, y AddDynamic
	// sobre un delegado ya atado no avisa: para el editor en seco. Es el
	// ensure que tumbaba este proyecto, asi que se pregunta antes.
	if (Fogonazo != nullptr && GetOwner() != nullptr && GetOwner()->GetRootComponent() != nullptr)
	{
		Fogonazo->AttachToComponent(GetOwner()->GetRootComponent(), FAttachmentTransformRules::SnapToTargetNotIncludingScale);
		Fogonazo->SetRelativeLocation(FlashOffset);
		Fogonazo->SetLightColor(FlashColor);
		Fogonazo->SetAttenuationRadius(FlashRadius);
		Fogonazo->SetIntensity(0.0f);
		Fogonazo->SetVisibility(false);
	}

	if (ACharacter* const Personaje = DuenyoPersonaje())
	{
		if (!Personaje->LandedDelegate.IsAlreadyBound(this, &UJetpackDashComponent::AlAterrizar))
		{
			Personaje->LandedDelegate.AddDynamic(this, &UJetpackDashComponent::AlAterrizar);
		}
	}
}

void UJetpackDashComponent::EndPlay(const EEndPlayReason::Type Motivo)
{
	if (ACharacter* const Personaje = DuenyoPersonaje())
	{
		Personaje->LandedDelegate.RemoveDynamic(this, &UJetpackDashComponent::AlAterrizar);
	}

	Super::EndPlay(Motivo);
}

ACharacter* UJetpackDashComponent::DuenyoPersonaje() const
{
	return Cast<ACharacter>(GetOwner());
}

void UJetpackDashComponent::AlAterrizar(const FHitResult& Golpe)
{
	DashesGastados = 0;
}

bool UJetpackDashComponent::CanDash() const
{
	const ACharacter* const Personaje = DuenyoPersonaje();
	if (Personaje == nullptr || Personaje->GetCharacterMovement() == nullptr)
	{
		return false;
	}

	if (bOnlyWhileFalling && !Personaje->GetCharacterMovement()->IsFalling())
	{
		return false;
	}

	if (DashesGastados >= DashesPerAirborne)
	{
		return false;
	}

	return GetCooldownRemaining() <= 0.0f;
}

float UJetpackDashComponent::GetCooldownRemaining() const
{
	const UWorld* const Mundo = GetWorld();
	if (Mundo == nullptr)
	{
		return 0.0f;
	}

	const float Pasado = Mundo->GetTimeSeconds() - UltimoDash;
	return FMath::Max(0.0f, DashCooldown - Pasado);
}

FVector UJetpackDashComponent::DireccionDeEsquiva() const
{
	const ACharacter* const Personaje = DuenyoPersonaje();
	if (Personaje == nullptr)
	{
		return FVector::ZeroVector;
	}

	// La entrada de este fotograma es lo que el jugador esta pidiendo, asi que
	// es la direccion honesta: esquivas hacia donde ya te inclinabas. Ojo, hay
	// que leerla ANTES de que el movimiento la consuma; por eso se usa
	// GetLastInputVector y no GetPendingInputVector, que a esta altura del
	// fotograma puede venir ya vacio.
	FVector Pedida = Personaje->GetCharacterMovement() != nullptr
		? Personaje->GetCharacterMovement()->GetLastInputVector()
		: FVector::ZeroVector;
	Pedida.Z = 0.0f;

	if (!Pedida.IsNearlyZero())
	{
		return Pedida.GetSafeNormal();
	}

	// Sin entrada, de lado. Una esquiva hacia delante no esquiva nada, y el
	// jugador que pulsa sin moverse espera apartarse, no avanzar.
	const FRotator Mirada(0.0f, Personaje->GetControlRotation().Yaw, 0.0f);
	return FRotationMatrix(Mirada).GetUnitAxis(EAxis::Y);
}

bool UJetpackDashComponent::TryDash()
{
	if (!CanDash())
	{
		return false;
	}

	ACharacter* const Personaje = DuenyoPersonaje();
	const FVector Hacia = DireccionDeEsquiva();
	if (Personaje == nullptr || Hacia.IsNearlyZero())
	{
		return false;
	}

	const FVector Impulso = Hacia * DashImpulse + FVector::UpVector * DashUpImpulse;

	// bXYOverride cierto: la esquiva SUSTITUYE la velocidad horizontal en vez
	// de sumarse. Sumando, esquivar mientras corres da un empujon enorme y
	// esquivar contra tu propia inercia no hace nada; sustituyendo, la esquiva
	// vale siempre lo mismo, que es lo que se puede aprender a usar.
	//
	// La vertical NO se sustituye: con bZOverride la esquiva borraria la caida
	// y el personaje se quedaria flotando un instante.
	Personaje->LaunchCharacter(Impulso, true, false);

	UltimoDash = GetWorld() != nullptr ? GetWorld()->GetTimeSeconds() : 0.0f;
	++DashesGastados;

	// Sin aviso, la esquiva se siente como un empujon raro: el personaje se
	// mueve y nada dice por que. Las dos senyales no tocan la fisica.
	if (UAimCameraComponent* const Camara = GetOwner()->FindComponentByClass<UAimCameraComponent>())
	{
		if (CameraKick > 0.0f)
		{
			Camara->Golpe(CameraKick);
		}
	}

	if (Fogonazo != nullptr)
	{
		Fogonazo->SetIntensity(FlashIntensity);
		Fogonazo->SetVisibility(true);
	}

	if (UWorld* const Mundo = GetWorld())
	{
		Mundo->GetTimerManager().SetTimer(RelojImpulso, this, &UJetpackDashComponent::AcabarImpulso, DashDuration, false);
	}

	OnDashed.Broadcast(Hacia);
	return true;
}

void UJetpackDashComponent::AcabarImpulso()
{
	if (Fogonazo != nullptr)
	{
		Fogonazo->SetIntensity(0.0f);
		Fogonazo->SetVisibility(false);
	}

	ACharacter* const Personaje = DuenyoPersonaje();
	UCharacterMovementComponent* const Mov = Personaje != nullptr ? Personaje->GetCharacterMovement() : nullptr;
	if (Mov == nullptr)
	{
		return;
	}

	// Solo la horizontal. Recortar tambien la vertical seria frenar la caida,
	// y el jugador leeria eso como que la gravedad cambia al esquivar.
	FVector V = Mov->Velocity;
	V.X *= DashEndSpeedFraction;
	V.Y *= DashEndSpeedFraction;
	Mov->Velocity = V;
}
