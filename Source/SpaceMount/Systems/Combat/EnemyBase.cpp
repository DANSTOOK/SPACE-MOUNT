// Space Mount - Systems/Combat

#include "Systems/Combat/EnemyBase.h"

#include "Systems/Combat/HealthComponent.h"
#include "Systems/Combat/WeaponBase.h"
#include "Systems/Combat/EnemyAIController.h"
#include "Systems/Combat/EnemyRankDataAsset.h"
#include "Systems/Inventory/PickupActorBase.h"
#include "Systems/Inventory/ItemDataAsset.h"

#include "Components/CapsuleComponent.h"
#include "Components/WidgetComponent.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Engine/World.h"
#include "Math/RandomStream.h"

DEFINE_LOG_CATEGORY_STATIC(LogSpaceMountEnemy, Log, All);

AEnemyBase::AEnemyBase()
{
	// Sin Tick: el encare lo lleva el foco del AIController y los disparos un
	// temporizador. Nada que mirar cada fotograma.
	PrimaryActorTick.bCanEverTick = false;

	AIControllerClass = AEnemyAIController::StaticClass();
	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;

	Health = CreateDefaultSubobject<UHealthComponent>(TEXT("Health"));

	// La chapa de estado. La clase del widget la pone el Blueprint hijo: aqui
	// solo se declara el hueco, que es la misma division que con el arma.
	StatusWidget = CreateDefaultSubobject<UWidgetComponent>(TEXT("StatusWidget"));
	StatusWidget->SetupAttachment(GetRootComponent());
	StatusWidget->SetRelativeLocation(FVector(0.0f, 0.0f, StatusWidgetHeight));
	StatusWidget->SetWidgetSpace(EWidgetSpace::Screen);
	StatusWidget->SetDrawAtDesiredSize(true);
	// Que no pare el trazo del laser ni el raton: es decoracion.
	StatusWidget->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	StatusWidget->SetGenerateOverlapEvents(false);
	// Nace apagada. Se enciende sola al sospechar o al recibir el primer tiro;
	// un mapa con la vida de todo el mundo siempre a la vista es ruido.
	StatusWidget->SetHiddenInGame(true);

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
	// Antes de Super: ahi arranca el componente de vida, y tiene que llenarse ya
	// con la vida del rango. El arma tambien se decide antes de generarla.
	AplicarRango();

	Super::BeginPlay();

	if (Health != nullptr)
	{
		// Un BeginPlay puede correr dos veces sobre el mismo actor, y atar un
		// delegado dinamico que YA esta atado dispara el ensure
		// «InvocationList[CurFunctionIndex] != InDelegate», que para el editor en
		// seco. Tumbo la sesion en mitad de una prueba de PIE, y es el mismo
		// ensure que este proyecto arrastraba sin explicacion.
		if (!Health->OnDeath.IsAlreadyBound(this, &AEnemyBase::HandleDeath))
		{
			Health->OnDeath.AddDynamic(this, &AEnemyBase::HandleDeath);
		}
		if (!Health->OnHealthChanged.IsAlreadyBound(this, &AEnemyBase::HandleHealthChanged))
		{
			Health->OnHealthChanged.AddDynamic(this, &AEnemyBase::HandleHealthChanged);
		}
	}

	if (StatusWidget != nullptr)
	{
		// La altura es EditDefaultsOnly, asi que un Blueprint puede subirla; el
		// constructor corrio antes de que ese valor se cargara.
		StatusWidget->SetRelativeLocation(FVector(0.0f, 0.0f, StatusWidgetHeight));
		if (StatusWidgetMaxDistance > 0.0f)
		{
			StatusWidget->SetCullDistance(StatusWidgetMaxDistance);
		}
	}

	if (GetWorld() != nullptr && StatusWidgetCheckInterval > 0.0f)
	{
		GetWorld()->GetTimerManager().SetTimer(ChapaTimer, this,
			&AEnemyBase::ActualizarChapa, StatusWidgetCheckInterval, true);
	}

	if (WeaponClass != nullptr && GetWorld() != nullptr)
	{
		FActorSpawnParameters Params;
		Params.Owner = this;
		Params.Instigator = this;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Weapon = GetWorld()->SpawnActor<AWeaponBase>(WeaponClass, GetActorTransform(), Params);
		if (Weapon != nullptr)
		{
			// Sin escala, como el casco y el blaster del jugador: los huesos de
			// este esqueleto llevan escala 100 en la pose de referencia y
			// heredarla deja el arma cien veces mas grande.
			USceneComponent* const Padre = GetMesh() != nullptr
				? static_cast<USceneComponent*>(GetMesh())
				: static_cast<USceneComponent*>(GetRootComponent());
			Weapon->AttachToComponent(Padre,
				FAttachmentTransformRules::SnapToTargetNotIncludingScale, WeaponSocketName);
		}
	}
}

void AEnemyBase::AplicarRango()
{
	if (RankData == nullptr)
	{
		return;
	}

	if (Health != nullptr)
	{
		Health->SetMaxHealth(RankData->BaseHealth);
	}

	if (!RankData->WeaponActorClass.IsNull())
	{
		UClass* const Clase = RankData->WeaponActorClass.LoadSynchronous();
		if (Clase != nullptr && Clase->IsChildOf(AWeaponBase::StaticClass()))
		{
			WeaponClass = Clase;
		}
		else
		{
			// El enemigo solo sabe disparar un AWeaponBase. Con otra cosa se queda
			// con el arma de su Blueprint, y se dice: un desarmado mudo no se ve.
			UE_LOG(LogSpaceMountEnemy, Warning,
				TEXT("%s: el arma del rango %s no es un AWeaponBase."),
				*GetNameSafe(this), *GetNameSafe(RankData));
		}
	}

	// Los numeros de IA viven en el controlador, que ya esta poseyendo al peon
	// cuando llega su BeginPlay. Si poseyera mas tarde, los recoge el mismo en
	// OnPossess.
	if (AEnemyAIController* const Mando = Cast<AEnemyAIController>(GetController()))
	{
		Mando->AplicarNumerosDeRango(*RankData);
	}
}

void AEnemyBase::HandleDeath(AActor* Killer)
{
	UE_LOG(LogSpaceMountEnemy, Log, TEXT("%s abatido."), *GetNameSafe(this));

	// Un cadaver no vigila ni tiene barra de vida. Se apaga aqui y no en el
	// Blueprint porque morir es lo mismo para todos los enemigos.
	SetAwareness(EEnemyAwareness::Tranquilo, 0.0f);
	if (GetWorld() != nullptr)
	{
		GetWorld()->GetTimerManager().ClearTimer(ChapaTimer);
	}
	if (StatusWidget != nullptr)
	{
		StatusWidget->SetHiddenInGame(true);
	}

	// El botin primero: si el cuerpo se borra antes, el transform del que salen
	// los pickups ya no vale nada.
	DropLoot();

	if (UCharacterMovementComponent* const Mov = GetCharacterMovement())
	{
		Mov->StopMovementImmediately();
		Mov->DisableMovement();
	}

	// El arma se va con el: si no, queda flotando donde estaba la mano.
	if (Weapon != nullptr)
	{
		Weapon->Destroy();
		Weapon = nullptr;
	}
	CurrentTarget = nullptr;

	BP_OnDied(Killer);

	if (CorpseLifeSpan > 0.0f)
	{
		// El cuerpo se queda a la vista mientras cae y luego se va solo.
		//
		// La colision NO se apaga entera: eso lo dejaria caer a traves del
		// suelo a mitad de la animacion. Lo que se quita es el canal de
		// visibilidad, que es por donde traza el laser, para que un cadaver no
		// siga parando los disparos de los que vienen detras. Es la misma regla
		// que se le aplica al jugador al morir.
		if (UPrimitiveComponent* const Raiz = Cast<UPrimitiveComponent>(GetRootComponent()))
		{
			Raiz->SetCollisionResponseToChannel(ECC_Visibility, ECR_Ignore);
		}
		if (USkeletalMeshComponent* const Malla = GetMesh())
		{
			Malla->SetCollisionResponseToChannel(ECC_Visibility, ECR_Ignore);
		}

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

bool AEnemyBase::IsDead() const
{
	return Health != nullptr && Health->IsDead();
}

void AEnemyBase::HandleHealthChanged(float NewHealth, float MaxHealth, float Delta, const UDamageType* DamageType)
{
	if (StatusWidget == nullptr || IsDead())
	{
		return;
	}

	if (MaxHealth > 0.0f && NewHealth < MaxHealth)
	{
		ActualizarChapa();
	}
}

void AEnemyBase::ActualizarChapa()
{
	if (StatusWidget == nullptr)
	{
		return;
	}
	if (IsDead())
	{
		StatusWidget->SetHiddenInGame(true);
		return;
	}

	// Lo de siempre: tranquilo y con la vida llena no hay nada que contar.
	bool bVer = (Awareness != EEnemyAwareness::Tranquilo)
		|| (Health != nullptr && Health->GetHealthPercent() < 1.0f);

	// Y lo nuevo: un UWidgetComponent en espacio de PANTALLA se dibuja
	// proyectando su posicion de mundo, y detras de la camara esa proyeccion
	// no significa nada: la chapa aparece en un sitio cualquiera del cuadro.
	// Asi salia un "!" pegado al casco del jugador mientras el enemigo que lo
	// emitia estaba a su espalda.
	if (bVer)
	{
		if (APlayerController* const Mando = UGameplayStatics::GetPlayerController(this, 0))
		{
			FVector Ojo;
			FRotator Mirada;
			Mando->GetPlayerViewPoint(Ojo, Mirada);
			const FVector Hacia = GetActorLocation() - Ojo;
			const float Lejos = Hacia.Size();
			// 0,1 y no 0: justo en el borde del cuadro la proyeccion ya se
			// dispara, asi que se corta un poco antes de los 90 grados.
			bVer = Lejos > KINDA_SMALL_NUMBER
				&& FVector::DotProduct(Mirada.Vector(), Hacia / Lejos) > 0.1f
				&& (StatusWidgetMaxDistance <= 0.0f || Lejos < StatusWidgetMaxDistance);
		}
	}

	StatusWidget->SetHiddenInGame(!bVer);
}

bool AEnemyBase::IsWeaponReady_Implementation() const
{
	// Guardia solo cuando te ha visto de verdad. Durante la sospecha todavia
	// esta mirando, no apuntando: si levantara el arma con la interrogacion
	// encima, la interrogacion no significaria nada.
	return Awareness == EEnemyAwareness::Alerta && !IsDead();
}

void AEnemyBase::SetAwareness(EEnemyAwareness NuevoEstado, float Fraccion)
{
	const float Limpia = FMath::Clamp(Fraccion, 0.0f, 1.0f);

	// Sin esta guarda el delegado suena doce veces por segundo, que es el
	// ritmo del medidor, y el widget se repinta entero cada vez. Solo se avisa
	// cuando cambia el estado o cuando la barra se mueve de forma apreciable.
	const bool bCambiaEstado = (NuevoEstado != Awareness);
	const bool bCambiaBarra = !FMath::IsNearlyEqual(Limpia, AwarenessFraction, 0.01f);
	if (!bCambiaEstado && !bCambiaBarra)
	{
		return;
	}

	Awareness = NuevoEstado;
	AwarenessFraction = Limpia;

	// La chapa se ve en cuanto hay algo que contar. Tranquilo y a cero es el
	// unico caso en que no hay nada.
	ActualizarChapa();

	OnAwarenessChanged.Broadcast(Awareness, AwarenessFraction);
	BP_OnAwarenessChanged(Awareness, AwarenessFraction);
}

void AEnemyBase::SetTarget(AActor* Blanco)
{
	// Solo avisa si cambia. El controlador llama a esto desde Enganchar, que
	// puede repetirse mientras te tiene a la vista: sin esta guarda el gesto de
	// haberte visto saltaria una y otra vez.
	if (CurrentTarget == Blanco)
	{
		return;
	}

	CurrentTarget = Blanco;
	BP_OnTargetChanged(Blanco);
}

bool AEnemyBase::FireAtTarget()
{
	if (Weapon == nullptr || CurrentTarget == nullptr || IsDead())
	{
		return false;
	}

	const bool bSalio = Weapon->Fire(this);
	if (bSalio)
	{
		// Solo cuando el tiro SALE. Con el arma caliente Fire devuelve false, y
		// un retroceso sin disparo se lee como un fallo del juego.
		BP_OnFired();
	}

	return bSalio;
}

void AEnemyBase::GetActorEyesViewPoint(FVector& OutLocation, FRotator& OutRotation) const
{
	OutLocation = GetActorLocation() + FVector(0.0f, 0.0f, EyeHeight);

	if (CurrentTarget != nullptr)
	{
		// Al centro del blanco, no a sus pies: la capsula del jugador mide
		// 180 y apuntar a su origen daria siempre al suelo.
		OutRotation = (CurrentTarget->GetActorLocation() - OutLocation).Rotation();
		return;
	}

	OutRotation = GetActorRotation();
}
