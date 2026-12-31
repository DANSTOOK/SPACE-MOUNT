// Space Mount - Systems/Combat

#include "Systems/Combat/EnemyAIController.h"

#include "Systems/Combat/EnemyBase.h"
#include "Systems/Combat/HealthComponent.h"
#include "Perception/AIPerceptionComponent.h"
#include "Perception/AISenseConfig_Sight.h"
#include "Perception/AISense_Sight.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/Controller.h"
#include "Engine/World.h"
#include "TimerManager.h"
#include "NavigationSystem.h"
#include "Navigation/PathFollowingComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Character.h"

DEFINE_LOG_CATEGORY_STATIC(LogSpaceMountIA, Log, All);

AEnemyAIController::AEnemyAIController()
{
	// Este SI tiene Tick, y hace falta: el giro hacia el foco lo calcula
	// AAIController::Tick, asi que apagarlo deja al enemigo disparandote de
	// espaldas. La regla del proyecto prohibe Tick para logica de inventario,
	// dano o crafteo; girar la cabeza es justo para lo que esta, y ademas lo
	// lleva el motor, no nosotros. Los disparos siguen yendo por temporizador.
	PrimaryActorTick.bCanEverTick = true;

	Percepcion = CreateDefaultSubobject<UAIPerceptionComponent>(TEXT("Percepcion"));
	Vista = CreateDefaultSubobject<UAISenseConfig_Sight>(TEXT("Vista"));

	Vista->SightRadius = SightRadius;
	Vista->LoseSightRadius = LoseSightRadius;
	Vista->PeripheralVisionAngleDegrees = VisionAngle;
	Vista->SetMaxAge(5.0f);
	Vista->AutoSuccessRangeFromLastSeenLocation = -1.0f;

	// Sin bDetectNeutrals el jugador no se ve NUNCA: no hay equipos montados,
	// asi que todo el mundo es neutral y el filtro por defecto solo deja pasar
	// enemigos. Es el fallo clasico de la percepcion y no da ningun aviso.
	Vista->DetectionByAffiliation.bDetectEnemies = true;
	Vista->DetectionByAffiliation.bDetectNeutrals = true;
	Vista->DetectionByAffiliation.bDetectFriendlies = false;

	Percepcion->ConfigureSense(*Vista);
	Percepcion->SetDominantSense(Vista->GetSenseImplementation());
	SetPerceptionComponent(*Percepcion);
}

void AEnemyAIController::BeginPlay()
{
	Super::BeginPlay();

	// El sentido de vista se configura en el constructor, asi que se queda con
	// los valores que tuvieran los miembros ENTONCES. Un Blueprint hijo que
	// cambie SightRadius no los toca: medido en PIE, el CDO decia 1500/1900 y
	// el sentido seguia en 2200/2800, asi que el enemigo nunca te perdia de
	// vista y no volvia a patrullar nunca. Hay que reconfigurarlo aqui, donde
	// los valores del Blueprint ya estan cargados.
	if (Vista != nullptr && Percepcion != nullptr)
	{
		Vista->SightRadius = SightRadius;
		Vista->LoseSightRadius = LoseSightRadius;
		Vista->PeripheralVisionAngleDegrees = VisionAngle;
		Percepcion->ConfigureSense(*Vista);
		Percepcion->RequestStimuliListenerUpdate();
	}

	if (Percepcion != nullptr)
	{
		if (!Percepcion->OnTargetPerceptionUpdated.IsAlreadyBound(this, &AEnemyAIController::AlPercibir))
		{
			Percepcion->OnTargetPerceptionUpdated.AddDynamic(this, &AEnemyAIController::AlPercibir);
		}
	}
}

void AEnemyAIController::OnPossess(APawn* InPawn)
{
	Super::OnPossess(InPawn);

	// Andando, el cuerpo mira adonde va; disparando, adonde apunta. Si se
	// dejara el yaw del controlador puesto siempre, el enemigo patrullaria
	// andando de lado.
	MirarPorDondeAnda(true);

	if (bPatrols)
	{
		Patrullar();
	}
}

void AEnemyAIController::MirarPorDondeAnda(bool bAndando)
{
	APawn* const Peon = GetPawn();
	if (Peon == nullptr)
	{
		return;
	}

	Peon->bUseControllerRotationYaw = !bAndando;
	if (ACharacter* const Pj = Cast<ACharacter>(Peon))
	{
		if (UCharacterMovementComponent* const Mov = Pj->GetCharacterMovement())
		{
			Mov->bOrientRotationToMovement = bAndando;
		}
	}
}

void AEnemyAIController::AlPercibir(AActor* Actor, FAIStimulus Stimulus)
{
	// Solo el jugador. Un enemigo viendo a otro enemigo no significa nada
	// todavia, y sin este filtro se disparan entre ellos en cuanto haya dos.
	const APawn* const Peon = Cast<APawn>(Actor);
	if (Peon == nullptr || Peon->GetController() == nullptr || !Peon->GetController()->IsPlayerController())
	{
		return;
	}

	if (Stimulus.WasSuccessfullySensed())
	{
		Enganchar(Actor);
	}
	else if (Actor == Target)
	{
		Soltar();
	}
}

void AEnemyAIController::Enganchar(AActor* Blanco)
{
	if (Blanco == Target)
	{
		return;
	}

	Target = Blanco;

	// Deja de PATRULLAR, que es deambular al azar, pero no deja de moverse: el
	// paseo se cambia por avanzar hacia el blanco. Antes aqui habia un
	// StopMovement a secas y el enemigo se clavaba en el sitio nada mas verte,
	// asi que no disparaba ni un tiro andando.
	if (UWorld* const Mundo = GetWorld())
	{
		Mundo->GetTimerManager().ClearTimer(RelojPatrulla);
	}

	// El cuerpo pasa a mirar al blanco en vez de adonde anda. Como ademas
	// avanza HACIA el, mirar y andar coinciden, y por eso el ciclo de andar
	// —que es solo hacia delante— sigue leyendose bien. Con un enemigo que
	// orbitara de lado haria falta locomocion de costado, que no existe.
	MirarPorDondeAnda(false);
	ReposicionarEnCombate();

	SetFocus(Blanco, EAIFocusPriority::Gameplay);

	if (AEnemyBase* const Enemigo = Cast<AEnemyBase>(GetPawn()))
	{
		Enemigo->SetTarget(Blanco);
	}

	UE_LOG(LogSpaceMountIA, Verbose, TEXT("%s ve a %s."), *GetNameSafe(GetPawn()), *GetNameSafe(Blanco));

	if (UWorld* const World = GetWorld())
	{
		World->GetTimerManager().SetTimer(RelojDisparo, this, &AEnemyAIController::Disparar,
			FireInterval, /*bLoop=*/true, /*FirstDelay=*/ReactionTime);
	}
}

void AEnemyAIController::Soltar()
{
	Target = nullptr;
	ClearFocus(EAIFocusPriority::Gameplay);

	if (AEnemyBase* const Enemigo = Cast<AEnemyBase>(GetPawn()))
	{
		Enemigo->SetTarget(nullptr);
	}

	if (UWorld* const World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(RelojDisparo);
	}

	MirarPorDondeAnda(true);
	if (bPatrols)
	{
		Patrullar();
	}
}

void AEnemyAIController::Disparar()
{
	AEnemyBase* const Enemigo = Cast<AEnemyBase>(GetPawn());

	// El temporizador vive en el controlador y el peon puede haber muerto
	// entre dos disparos: sin esta salida seguiria sonando con el peon a nulo.
	if (Enemigo == nullptr || Enemigo->IsDead() || Target == nullptr)
	{
		Soltar();
		return;
	}

	// La percepcion avisa al perder de vista, pero ese aviso no siempre llega
	// cuando el estimulo caduca: medido en PIE, dos de cada tres enemigos se
	// quedaron enganchados al jugador a 25 metros y no volvieron a patrullar.
	// La distancia es determinista y no depende de que el evento salte.
	if (FVector::Dist(Enemigo->GetActorLocation(), Target->GetActorLocation()) > LoseSightRadius)
	{
		Soltar();
		return;
	}

	// Un cadaver no es un blanco. Sin esto el enemigo sigue vaciando el cargador
	// sobre el jugador muerto y no vuelve a patrullar nunca.
	if (const UHealthComponent* const VidaBlanco = Target->FindComponentByClass<UHealthComponent>())
	{
		if (VidaBlanco->IsDead())
		{
			Soltar();
			return;
		}
	}

	// No disparar a traves de una caja. El trazo chocaria con ella, asi que no
	// haria danyo igualmente, pero el enemigo se quedaria plantado disparando
	// a una pared en vez de parecer que te ha perdido.
	if (!LineOfSightTo(Target))
	{
		return;
	}

	// Recolocarse va ANTES de disparar y en el mismo reloj: asi no hace falta
	// un segundo temporizador ni un Tick para seguirte. El coste es que la
	// decision de acercarse se toma cada FireInterval y no cada fotograma, que
	// para un blanco que anda a 300 cm/s sobra de lejos.
	ReposicionarEnCombate();

	Enemigo->FireAtTarget();
}

void AEnemyAIController::ReposicionarEnCombate()
{
	APawn* const Peon = GetPawn();
	if (Peon == nullptr || Target == nullptr)
	{
		return;
	}

	if (!bAdvancesInCombat)
	{
		StopMovement();
		return;
	}

	const float Distancia = FVector::Dist(Peon->GetActorLocation(), Target->GetActorLocation());

	if (Distancia > CombatDistance)
	{
		// MoveToActor y no MoveToLocation: el blanco se mueve, y asi el camino
		// se recalcula solo en vez de apuntar a donde estabas hace dos segundos.
		MoveToActor(Target, /*AcceptanceRadius=*/CombatDistance * 0.9f);
	}
	else
	{
		// Ya esta a tiro: plantarse. Sin esto se te pega encima y el trazo sale
		// desde dentro de tu capsula.
		StopMovement();
	}
}

void AEnemyAIController::Patrullar()
{
	APawn* const Peon = GetPawn();
	UWorld* const Mundo = GetWorld();
	if (Peon == nullptr || Mundo == nullptr || Target != nullptr || !bPatrols)
	{
		return;
	}

	UNavigationSystemV1* const Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(Mundo);
	if (Nav == nullptr)
	{
		// Sin NavMesh en el nivel no hay adonde ir. No es un error del
		// enemigo: es que al mapa le falta un NavMeshBoundsVolume.
		UE_LOG(LogSpaceMountIA, Warning, TEXT("%s no puede patrullar: el nivel no tiene navegacion."),
			*GetNameSafe(Peon));
		return;
	}

	// Alrededor de donde esta AHORA, no de donde nacio: asi deambula de
	// verdad en vez de dar vueltas sobre su punto de aparicion.
	FNavLocation Destino;
	if (Nav->GetRandomReachablePointInRadius(Peon->GetActorLocation(), PatrolRadius, Destino))
	{
		MoveToLocation(Destino.Location, /*AcceptanceRadius=*/60.0f);
	}
	else
	{
		// Ni un punto alcanzable: reintentar mas tarde en vez de quedarse
		// parado para siempre.
		Mundo->GetTimerManager().SetTimer(RelojPatrulla, this, &AEnemyAIController::Patrullar,
			PatrolPause * 2.0f, false);
	}
}

void AEnemyAIController::OnMoveCompleted(FAIRequestID RequestID, const FPathFollowingResult& Result)
{
	Super::OnMoveCompleted(RequestID, Result);

	// Llegado (o atascado): esperar un poco y elegir otro sitio. La pausa es
	// lo que separa un paseo de un enemigo que patina sin parar.
	if (Target != nullptr || !bPatrols)
	{
		return;
	}

	if (UWorld* const Mundo = GetWorld())
	{
		Mundo->GetTimerManager().SetTimer(RelojPatrulla, this, &AEnemyAIController::Patrullar,
			PatrolPause, false);
	}
}
