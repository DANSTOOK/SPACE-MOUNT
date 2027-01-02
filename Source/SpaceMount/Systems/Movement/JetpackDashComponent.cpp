// Space Mount - Systems/Movement

#include "JetpackDashComponent.h"

#include "Systems/Combat/AimCameraComponent.h"

#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Controller.h"
#include "TimerManager.h"

UJetpackDashComponent::UJetpackDashComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UJetpackDashComponent::BeginPlay()
{
	Super::BeginPlay();

	// Un BeginPlay puede correr dos veces sobre el mismo actor, y AddDynamic
	// sobre un delegado ya atado no avisa: para el editor en seco. Es el
	// ensure que tumbaba este proyecto, asi que se pregunta antes.
	JetpackRestante = JetpackSeconds;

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

	// Tocar suelo rellena el deposito y apaga el propulsor. Sin esto se podria
	// aterrizar con el jetpack encendido y seguir empujando contra el suelo.
	StopJetpack();
	JetpackRestante = JetpackSeconds;
}

EDashDirection UJetpackDashComponent::SentidoDe(const FVector& Hacia) const
{
	const ACharacter* const Personaje = DuenyoPersonaje();
	if (Personaje == nullptr)
	{
		return EDashDirection::Atras;
	}

	// Contra el frente del CONTROL, no el del actor: con el arma guardada el
	// cuerpo mira hacia donde anda, asi que el frente del actor seria el de la
	// propia esquiva y daria "adelante" siempre.
	const FRotator Mirada(0.0f, Personaje->GetControlRotation().Yaw, 0.0f);
	const FVector Frente = FRotationMatrix(Mirada).GetUnitAxis(EAxis::X);
	const FVector Derecha = FRotationMatrix(Mirada).GetUnitAxis(EAxis::Y);

	const float Delante = FVector::DotProduct(Hacia, Frente);
	const float Lado = FVector::DotProduct(Hacia, Derecha);

	if (FMath::Abs(Delante) >= FMath::Abs(Lado))
	{
		return Delante >= 0.0f ? EDashDirection::Adelante : EDashDirection::Atras;
	}
	return Lado >= 0.0f ? EDashDirection::Derecha : EDashDirection::Izquierda;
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

float UJetpackDashComponent::GetDashCooldownFraction() const
{
	if (DashCooldown <= 0.0f)
	{
		return 1.0f;
	}
	return FMath::Clamp(1.0f - GetCooldownRemaining() / DashCooldown, 0.0f, 1.0f);
}

float UJetpackDashComponent::GetJetpackFraction() const
{
	if (JetpackSeconds <= 0.0f)
	{
		return 0.0f;
	}
	return FMath::Clamp(JetpackRestante / JetpackSeconds, 0.0f, 1.0f);
}

bool UJetpackDashComponent::TryJetpack()
{
	ACharacter* const Personaje = DuenyoPersonaje();
	UCharacterMovementComponent* const Mov = Personaje != nullptr ? Personaje->GetCharacterMovement() : nullptr;
	if (Mov == nullptr || !Mov->IsFalling() || bJetpackActivo)
	{
		return false;
	}

	const UWorld* const Mundo = GetWorld();
	const float Ahora = Mundo != nullptr ? Mundo->GetTimeSeconds() : 0.0f;
	if (Ahora - UltimoJetpack < JetpackCooldown && JetpackRestante < JetpackSeconds)
	{
		return false;
	}

	if (JetpackRestante <= 0.0f)
	{
		return false;
	}

	bJetpackActivo = true;
	if (UWorld* const M = GetWorld())
	{
		M->GetTimerManager().SetTimer(RelojJetpack, this, &UJetpackDashComponent::PulsoJetpack, JetpackPaso, true, 0.0f);
	}

	OnJetpackChanged.Broadcast(true);
	return true;
}

void UJetpackDashComponent::StopJetpack()
{
	if (!bJetpackActivo)
	{
		return;
	}

	bJetpackActivo = false;
	if (UWorld* const Mundo = GetWorld())
	{
		Mundo->GetTimerManager().ClearTimer(RelojJetpack);
		UltimoJetpack = Mundo->GetTimeSeconds();
	}

	OnJetpackChanged.Broadcast(false);
}

void UJetpackDashComponent::PulsoJetpack()
{
	ACharacter* const Personaje = DuenyoPersonaje();
	UCharacterMovementComponent* const Mov = Personaje != nullptr ? Personaje->GetCharacterMovement() : nullptr;
	if (Mov == nullptr || !Mov->IsFalling())
	{
		StopJetpack();
		return;
	}

	JetpackRestante -= JetpackPaso;
	if (JetpackRestante <= 0.0f)
	{
		JetpackRestante = 0.0f;
		StopJetpack();
		return;
	}

	// Se SUMA aceleracion y se acota la subida, en vez de escribir la
	// velocidad: escribiendola, el jetpack cancelaria la caida de golpe y se
	// sentiria como un ascensor. Sumando, la gravedad sigue ahi y el
	// propulsor pelea contra ella, que es lo que se quiere notar.
	FVector V = Mov->Velocity;
	V.Z = FMath::Min(V.Z + JetpackAccel * JetpackPaso, JetpackMaxClimb);
	Mov->Velocity = V;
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

	// El sentido decide cuanto rinde: apartarse vale mas que avanzar.
	const EDashDirection Sentido = SentidoDe(Hacia);
	float Escala = DashSideScale;
	if (Sentido == EDashDirection::Adelante)
	{
		Escala = DashForwardScale;
	}
	else if (Sentido == EDashDirection::Atras)
	{
		Escala = DashBackScale;
	}

	const FVector Impulso = Hacia * (DashImpulse * Escala) + FVector::UpVector * DashUpImpulse;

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

	if (UWorld* const Mundo = GetWorld())
	{
		Mundo->GetTimerManager().SetTimer(RelojImpulso, this, &UJetpackDashComponent::AcabarImpulso, DashDuration, false);
	}

	OnDashed.Broadcast(Hacia, Sentido);
	return true;
}

void UJetpackDashComponent::AcabarImpulso()
{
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
