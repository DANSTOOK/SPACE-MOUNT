// Space Mount - Systems/Combat

#include "Systems/Combat/AimCameraComponent.h"

#include "GameFramework/SpringArmComponent.h"
#include "Camera/CameraComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Pawn.h"

UAimCameraComponent::UAimCameraComponent()
{
	// Nace apagado. Solo tickea mientras hay mezcla en marcha; ver la
	// explicacion de la cabecera.
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
}

void UAimCameraComponent::BeginPlay()
{
	Super::BeginPlay();
	Resolver();
}

void UAimCameraComponent::Resolver()
{
	AActor* const Duenyo = GetOwner();
	if (Duenyo == nullptr)
	{
		return;
	}

	if (Brazo == nullptr)
	{
		Brazo = Duenyo->FindComponentByClass<USpringArmComponent>();
	}
	if (Camara == nullptr)
	{
		Camara = Duenyo->FindComponentByClass<UCameraComponent>();
	}

	// El encuadre de reposo se LEE del Blueprint en vez de escribirse aqui:
	// si manyana alguien mueve la camara en el panel de componentes, volver de
	// apuntar tiene que devolverla donde el artista la dejo, no a un 400 que
	// este escrito en C++.
	if (!bReposoLeido && Brazo != nullptr)
	{
		ArmLengthHip = Brazo->TargetArmLength;
		SocketOffsetHip = Brazo->SocketOffset;
		if (Camara != nullptr)
		{
			FovHip = Camara->FieldOfView;
		}
		bReposoLeido = true;

		// La sonda del brazo venia a 12 cm de radio: con el personaje pegado a una
		// caja la camara se metia hasta 147 cm en vez de los 230 pedidos, y a esa
		// distancia el desplazamiento lateral saca al personaje del cuadro. Con 5
		// el brazo solo cede ante geometria de verdad.
		Brazo->ProbeSize = 5.0f;
	}
}

void UAimCameraComponent::SetAiming(bool bNuevoApuntando)
{
	if (bApuntando == bNuevoApuntando)
	{
		return;
	}

	bApuntando = bNuevoApuntando;
	Resolver();

	// Encender el tick es lo unico que hace falta: el destino lo decide
	// bApuntando y el Tick lo persigue hasta llegar, y entonces se apaga solo.
	if (Brazo != nullptr || Camara != nullptr)
	{
		SetComponentTickEnabled(true);
	}
}

void UAimCameraComponent::SetWeaponReady(bool bNuevoArmaFuera)
{
	if (bArmaFuera == bNuevoArmaFuera)
	{
		return;
	}

	bArmaFuera = bNuevoArmaFuera;
	AplicarRotacion(bArmaFuera);

	// Sacar o guardar el arma cambia el encuadre, no solo la rotacion: hay que
	// encender el tick aqui tambien o la camara se quedaria en el de la cadera
	// hasta que alguien pulsara el boton derecho.
	Resolver();
	if (Brazo != nullptr || Camara != nullptr)
	{
		SetComponentTickEnabled(true);
	}
}

void UAimCameraComponent::AplicarRotacion(bool bEnGuardia)
{
	APawn* const Peon = Cast<APawn>(GetOwner());
	if (Peon == nullptr)
	{
		return;
	}

	ACharacter* const Pj = Cast<ACharacter>(Peon);
	UCharacterMovementComponent* const Mov = (Pj != nullptr) ? Pj->GetCharacterMovement() : nullptr;
	if (Mov == nullptr)
	{
		return;
	}

	if (bEnGuardia)
	{
		// Con el arma fuera el personaje se queda de espaldas a la camara y
		// gira CON ella, que es lo que hace cualquier tercera persona con
		// arma. Sin esto, bOrientRotationToMovement le hace mirar adonde anda:
		// al retroceder hacia la camara se daba la vuelta y disparaba de cara.
		//
		// El yaw NO se copia de golpe (bUseControllerRotationYaw): se persigue
		// a RotationRate grados por segundo con bUseControllerDesiredRotation,
		// asi que el giro se ve en vez de saltar.
		Peon->bUseControllerRotationYaw = false;
		Mov->bOrientRotationToMovement = false;
		Mov->bUseControllerDesiredRotation = true;
		Mov->RotationRate = FRotator(0.0f, AimTurnRate, 0.0f);
	}
	else
	{
		Peon->bUseControllerRotationYaw = false;
		Mov->bUseControllerDesiredRotation = false;
		Mov->bOrientRotationToMovement = true;
		Mov->RotationRate = FRotator(0.0f, 500.0f, 0.0f);
	}
}

void UAimCameraComponent::Destino(float& OutBrazo, float& OutFov, FVector& OutOffset) const
{
	// Apuntar manda sobre llevar el arma fuera, y llevarla fuera sobre la
	// cadera. El orden importa: apuntando el arma SIEMPRE esta fuera, asi que
	// preguntar primero por bArmaFuera dejaria el zoom sin aplicar nunca.
	if (bApuntando)
	{
		OutBrazo = ArmLengthAim;
		OutFov = FovAim;
		OutOffset = SocketOffsetAim;
		return;
	}

	if (bArmaFuera)
	{
		OutBrazo = ArmLengthReady;
		OutFov = FovReady;
		OutOffset = SocketOffsetReady;
		return;
	}

	OutBrazo = ArmLengthHip;
	OutFov = FovHip;
	OutOffset = SocketOffsetHip;
}

void UAimCameraComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	float BrazoDestino = 0.0f;
	float FovDestino = 0.0f;
	FVector OffsetDestino = FVector::ZeroVector;
	Destino(BrazoDestino, FovDestino, OffsetDestino);

	bool bLlegado = true;

	if (Brazo != nullptr)
	{
		Brazo->TargetArmLength = FMath::FInterpTo(Brazo->TargetArmLength, BrazoDestino, DeltaTime, BlendSpeed);
		Brazo->SocketOffset = FMath::VInterpTo(Brazo->SocketOffset, OffsetDestino, DeltaTime, BlendSpeed);

		bLlegado &= FMath::IsNearlyEqual(Brazo->TargetArmLength, BrazoDestino, 0.5f);
		bLlegado &= Brazo->SocketOffset.Equals(OffsetDestino, 0.5f);
	}

	if (Camara != nullptr)
	{
		Camara->SetFieldOfView(FMath::FInterpTo(Camara->FieldOfView, FovDestino, DeltaTime, BlendSpeed));
		bLlegado &= FMath::IsNearlyEqual(Camara->FieldOfView, FovDestino, 0.1f);
	}

	// FInterpTo es asintotico: nunca llega del todo. Sin este corte el
	// componente tickearia para siempre por centesimas de grado.
	if (bLlegado)
	{
		if (Brazo != nullptr)
		{
			Brazo->TargetArmLength = BrazoDestino;
			Brazo->SocketOffset = OffsetDestino;
		}
		if (Camara != nullptr)
		{
			Camara->SetFieldOfView(FovDestino);
		}
		SetComponentTickEnabled(false);
	}
}
