// Space Mount - Systems/Combat

#include "Systems/Combat/EnemyAIController.h"

#include "Systems/Combat/EnemyBase.h"
#include "Systems/Combat/EnemyRankDataAsset.h"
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
#include "Kismet/GameplayStatics.h"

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
	ConfigurarVista();

	if (Percepcion != nullptr)
	{
		if (!Percepcion->OnTargetPerceptionUpdated.IsAlreadyBound(this, &AEnemyAIController::AlPercibir))
		{
			Percepcion->OnTargetPerceptionUpdated.AddDynamic(this, &AEnemyAIController::AlPercibir);
		}
	}

	// El medidor de sospecha manda a partir de aqui. Va en temporizador y no
	// en el Tick que este controlador ya tiene porque doce pasadas por segundo
	// bastan para una barra que tarda mas de un segundo en llenarse, y el Tick
	// esta reservado para el giro hacia el foco, que si es por fotograma.
	if (UWorld* const Mundo = GetWorld())
	{
		Mundo->GetTimerManager().SetTimer(RelojSospecha, this, &AEnemyAIController::ActualizarSospecha,
			FMath::Max(AwarenessInterval, 0.02f), /*bLoop=*/true, /*FirstDelay=*/0.15f);
	}
}

void AEnemyAIController::OnPossess(APawn* InPawn)
{
	Super::OnPossess(InPawn);

	// Con rango, sus numeros mandan sobre los del Blueprint del controlador. Se
	// leen del peon porque RankData ya esta cargado aunque su BeginPlay no haya
	// corrido todavia.
	if (const AEnemyBase* const Enemigo = Cast<AEnemyBase>(InPawn))
	{
		if (const UEnemyRankDataAsset* const Rango = Enemigo->GetRankData())
		{
			AplicarNumerosDeRango(*Rango);
		}
	}

	// Andando, el cuerpo mira adonde va; disparando, adonde apunta. Si se
	// dejara el yaw del controlador puesto siempre, el enemigo patrullaria
	// andando de lado.
	MirarPorDondeAnda(true);

	if (bPatrols)
	{
		Patrullar();
	}
}

void AEnemyAIController::ConfigurarVista()
{
	if (Vista == nullptr || Percepcion == nullptr)
	{
		return;
	}

	Vista->SightRadius = SightRadius;
	Vista->LoseSightRadius = LoseSightRadius;
	Vista->PeripheralVisionAngleDegrees = VisionAngle;
	Percepcion->ConfigureSense(*Vista);
	Percepcion->RequestStimuliListenerUpdate();
}

void AEnemyAIController::AplicarNumerosDeRango(const UEnemyRankDataAsset& Rango)
{
	SightRadius = Rango.SightRadius;
	// Un dato mal puesto no puede dejar el radio de perder por debajo del de ver.
	LoseSightRadius = FMath::Max(Rango.LoseSightRadius, Rango.SightRadius);
	FireInterval = Rango.FireInterval;
	CombatDistance = Rango.CombatDistance;

	ConfigurarVista();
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

	// OJO: esto YA NO engancha ni suelta, y es deliberado.
	//
	// Enganchar aqui era detectarte en el fotograma en que asomabas, sin paso
	// intermedio: no habia ventana de sospecha ni interrogacion que mostrar,
	// porque el estimulo de la percepcion es binario. Quien decide ahora es
	// ActualizarSospecha, que mide rango, cono y linea de vision el mismo y
	// los convierte en una barra que se llena.
	//
	// El componente de percepcion se queda puesto: sus numeros son los mismos
	// y el dia que haya oido o dano sentido, el sentido nuevo entra aqui.
	UE_LOG(LogSpaceMountIA, VeryVerbose, TEXT("%s percibe a %s (%s)."),
		*GetNameSafe(GetPawn()), *GetNameSafe(Actor),
		Stimulus.WasSuccessfullySensed() ? TEXT("visto") : TEXT("perdido"));
}

bool AEnemyAIController::PuedeVerA(const AActor* Quien) const
{
	const APawn* const Peon = GetPawn();
	if (Peon == nullptr || Quien == nullptr)
	{
		return false;
	}

	// Ya enganchado se usa el radio largo. Si fuera el mismo, un jugador en el
	// borde entraria y saldria varias veces por segundo.
	const float Radio = (Target != nullptr) ? LoseSightRadius : SightRadius;
	const FVector Desde = Peon->GetActorLocation();
	const FVector Hasta = Quien->GetActorLocation();
	if (FVector::DistSquared(Desde, Hasta) > FMath::Square(Radio))
	{
		return false;
	}

	// El cono se mide en horizontal: un enemigo no deja de verte porque estes
	// un metro mas abajo, y medirlo en 3D con el pitch del cuerpo a cero daria
	// falsos negativos de cerca.
	const FVector Hacia = (Hasta - Desde).GetSafeNormal2D();
	const FVector Mirada = Peon->GetActorForwardVector().GetSafeNormal2D();
	if (Hacia.IsNearlyZero() || Mirada.IsNearlyZero())
	{
		return false;
	}
	if (FVector::DotProduct(Hacia, Mirada) < FMath::Cos(FMath::DegreesToRadians(VisionAngle)))
	{
		return false;
	}

	return LineOfSightTo(Quien);
}

void AEnemyAIController::ActualizarSospecha()
{
	AEnemyBase* const Enemigo = Cast<AEnemyBase>(GetPawn());
	UWorld* const Mundo = GetWorld();
	if (Mundo == nullptr)
	{
		return;
	}

	// Muerto o sin peon: parar el reloj, no dejarlo sonando en vacio.
	if (Enemigo == nullptr || Enemigo->IsDead())
	{
		Mundo->GetTimerManager().ClearTimer(RelojSospecha);
		return;
	}

	AActor* Jugador = Target;
	if (Jugador == nullptr)
	{
		Jugador = UGameplayStatics::GetPlayerPawn(this, 0);
	}

	// Un cadaver no se vigila. Sin esto el enemigo se queda en alerta mirando
	// al jugador muerto y no vuelve a patrullar.
	bool bBlancoValido = (Jugador != nullptr);
	if (bBlancoValido)
	{
		if (const UHealthComponent* const Vida = Jugador->FindComponentByClass<UHealthComponent>())
		{
			bBlancoValido = !Vida->IsDead();
		}
	}

	const float Paso = FMath::Max(AwarenessInterval, 0.02f);
	const bool bVisible = bBlancoValido && PuedeVerA(Jugador);

	if (bVisible)
	{
		// Cerca se reconoce casi al instante; en el borde del radio cuesta.
		const float Radio = FMath::Max((Target != nullptr) ? LoseSightRadius : SightRadius, 1.0f);
		const float Distancia = FVector::Dist(Enemigo->GetActorLocation(), Jugador->GetActorLocation());
		const float Cercania = FMath::Clamp(1.0f - (Distancia / Radio), 0.0f, 1.0f);
		const float Ritmo = FMath::Lerp(0.55f, 1.9f, Cercania);

		NivelSospecha += (Paso / FMath::Max(DetectionTime, 0.05f)) * Ritmo;
	}
	else
	{
		NivelSospecha -= Paso / FMath::Max(ForgetTime, 0.1f);
	}

	NivelSospecha = FMath::Clamp(NivelSospecha, 0.0f, 1.0f);

	EEnemyAwareness Nuevo = EEnemyAwareness::Tranquilo;
	if (NivelSospecha >= 1.0f)
	{
		Nuevo = EEnemyAwareness::Alerta;
	}
	else if (NivelSospecha > 0.015f)
	{
		Nuevo = EEnemyAwareness::Sospecha;
	}

	// Enganchar y soltar cuelgan del estado, no del estimulo: asi el disparo
	// no puede empezar antes de que la interrogacion se haya llenado.
	if (Nuevo == EEnemyAwareness::Alerta && Target == nullptr && bBlancoValido)
	{
		Enganchar(Jugador);
	}
	else if (Nuevo != EEnemyAwareness::Alerta && Target != nullptr)
	{
		Soltar();
	}

	Enemigo->SetAwareness(Nuevo, NivelSospecha);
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
	// Baja del tope al soltar. Sin esto la sospecha se queda en 1,0 y el
	// siguiente paso del medidor vuelve a enganchar en el acto: un bucle de
	// engancha-suelta doce veces por segundo. Queda alta a proposito, para
	// que volver a verte sea casi inmediato pero no gratis.
	NivelSospecha = FMath::Min(NivelSospecha, 0.6f);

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

	if (AEnemyBase* const Enemigo = Cast<AEnemyBase>(GetPawn()))
	{
		// Sale de guardia aqui tambien, no solo desde el medidor: Soltar lo
		// llama ademas Disparar cuando el blanco muere, y por ese camino el
		// medidor tardaria hasta ForgetTime en bajarlo.
		Enemigo->SetAwareness(EEnemyAwareness::Sospecha, FMath::Min(NivelSospecha, 0.6f));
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
