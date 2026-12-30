// Space Mount - Systems/Combat

#include "Systems/Combat/WeaponBase.h"

#include "Systems/Combat/DamageTypes.h"
#include "Systems/Combat/HealthComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "Engine/EngineTypes.h"
#include "Kismet/GameplayStatics.h"
#include "DrawDebugHelpers.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/Controller.h"
#include "TimerManager.h"

DEFINE_LOG_CATEGORY_STATIC(LogSpaceMountWeapon, Log, All);

AWeaponBase::AWeaponBase()
{
	// Nada de Tick: el arma solo hace algo cuando le dicen que dispare.
	PrimaryActorTick.bCanEverTick = false;

	MeshComponent = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	SetRootComponent(MeshComponent);

	// Sin colision: el arma va pegada a la mano y, con colision, empuja al
	// personaje que la lleva y se interpone en su propio trazo de disparo.
	MeshComponent->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	MeshComponent->SetGenerateOverlapEvents(false);

	DamageTypeClass = UDamageType_Laser::StaticClass();
}

bool AWeaponBase::CanFire() const
{
	const UWorld* const World = GetWorld();
	if (World == nullptr)
	{
		return false;
	}

	// Sobrecalentada no dispara, por mucho que haya pasado la cadencia.
	if (bOverheated)
	{
		return false;
	}

	return (World->GetTimeSeconds() - LastFireTime) >= FireInterval;
}

FVector AWeaponBase::GetMuzzleLocation() const
{
	if (MeshComponent == nullptr)
	{
		return GetActorLocation();
	}

	if (!MuzzleSocketName.IsNone() && MeshComponent->DoesSocketExist(MuzzleSocketName))
	{
		return MeshComponent->GetSocketLocation(MuzzleSocketName);
	}

	return MeshComponent->GetComponentTransform().TransformPosition(MuzzleOffset);
}

void AWeaponBase::GetAimLine(AActor* Shooter, FVector& OutStart, FVector& OutEnd) const
{
	FVector Origen = GetActorLocation();
	FRotator Mira = GetActorRotation();

	// La linea de punteria sale de la CAMARA, no de los ojos del peon.
	// Con camara en tercera persona el brazo de camara deja al observador unos
	// metros por detras: un rayo desde los ojos no pasa por el centro de la
	// pantalla, asi que el disparo caia al lado de la cruz. GetPlayerViewPoint
	// de un PlayerController devuelve el punto de vista del CameraManager, que
	// es exactamente lo que la cruz marca.
	bool bDesdeCamara = false;
	if (const APawn* const Peon = Cast<APawn>(Shooter))
	{
		if (const AController* const Mando = Peon->GetController())
		{
			Mando->GetPlayerViewPoint(Origen, Mira);
			bDesdeCamara = true;
		}
	}

	// Una IA sin camara sigue apuntando desde sus ojos.
	if (!bDesdeCamara && Shooter != nullptr)
	{
		Shooter->GetActorEyesViewPoint(Origen, Mira);
	}

	OutStart = Origen;
	OutEnd = Origen + Mira.Vector() * Range;
}

bool AWeaponBase::Fire(AActor* Shooter)
{
	UWorld* const World = GetWorld();
	if (World == nullptr || !CanFire())
	{
		return false;
	}

	LastFireTime = World->GetTimeSeconds();

	// El calor sube ANTES de trazar: el disparo numero diez sale, y es ese el
	// que deja el arma caliente. Si subiera despues, el jugador perderia un
	// disparo sin saber por que.
	++ShotsFired;
	if (ShotsBeforeOverheat > 0 && ShotsFired >= ShotsBeforeOverheat)
	{
		bOverheated = true;
		World->GetTimerManager().SetTimer(RelojEnfriado, this, &AWeaponBase::Enfriar, CooldownTime, false);
		BP_OnOverheated();
	}
	OnHeatChanged.Broadcast(ShotsFired, ShotsBeforeOverheat, bOverheated);

	// Dos trazos, y hacen falta los dos.
	//
	// El primero sale de la camara: es el que decide ADONDE apuntas, porque la
	// mira esta en el centro de la pantalla y no en la boca del arma.
	// El segundo sale del canyon hacia ese punto: es el disparo de verdad, y es
	// el que se dibuja, para que el rayo salga del arma y no de la cabeza.
	FVector OjosIni;
	FVector OjosFin;
	GetAimLine(Shooter, OjosIni, OjosFin);

	FCollisionQueryParams Params(SCENE_QUERY_STAT(SpaceMountWeaponFire), /*bTraceComplex=*/true);
	// Ni el arma ni quien dispara pueden ser su propio blanco: el trazo nace
	// dentro de la capsula del personaje y sin esto se le da a el mismo.
	Params.AddIgnoredActor(this);
	if (Shooter != nullptr)
	{
		Params.AddIgnoredActor(Shooter);
	}
	if (AActor* const Duenyo = GetOwner())
	{
		Params.AddIgnoredActor(Duenyo);
	}

	FHitResult HitCamara;
	const FVector PuntoMira = World->LineTraceSingleByChannel(HitCamara, OjosIni, OjosFin, ECC_Visibility, Params)
		? HitCamara.ImpactPoint
		: OjosFin;

	const FVector Inicio = GetMuzzleLocation();
	// Se alarga un poco mas alla del punto de mira: si se corta justo ahi, un
	// blanco a esa distancia exacta se queda en el canto del trazo y falla.
	// La dispersion se aplica aqui, sobre la direccion ya resuelta, y no sobre
	// el punto de mira: asi el cono se abre desde el canyon, que es de donde
	// sale el tiro, y no desde la camara.
	const FVector DireccionBase = (PuntoMira - Inicio).GetSafeNormal();
	const FVector Direccion = (SpreadDegrees > 0.0f)
		? FMath::VRandCone(DireccionBase, FMath::DegreesToRadians(SpreadDegrees))
		: DireccionBase;
	const FVector Fin = Inicio + Direccion * Range;

	FHitResult Hit;
	const bool bImpacto = World->LineTraceSingleByChannel(Hit, Inicio, Fin, ECC_Visibility, Params);

	// El ternario directo no compila: TSubclassOf<UDamageType> y UClass* no
	// tienen un tipo comun que el compilador pueda elegir. Se decide antes.
	const TSubclassOf<UDamageType> TipoDano = (DamageTypeClass != nullptr)
		? DamageTypeClass
		: TSubclassOf<UDamageType>(UDamageType_Laser::StaticClass());

	if (bImpacto && Hit.GetActor() != nullptr)
	{
		// ApplyPointDamage y no ApplyDamage: el punto de impacto y la normal son
		// lo que luego quiere el decal de quemadura y un posible dano por zona.
		UGameplayStatics::ApplyPointDamage(
			Hit.GetActor(),
			Damage,
			(Fin - Inicio).GetSafeNormal(),
			Hit,
			Shooter != nullptr ? Shooter->GetInstigatorController() : nullptr,
			this,
			TipoDano);

		UE_LOG(LogSpaceMountWeapon, Verbose, TEXT("Disparo de %s a %s: %.0f de dano."),
			*GetNameSafe(this), *GetNameSafe(Hit.GetActor()), Damage);

		// El marcador de impacto solo se enciende con lo que tiene vida: acertar
		// a una caja no es acertar a nadie. Se lee DESPUES de aplicar el dano,
		// asi que IsDead ya recoge el disparo que mata.
		if (const UHealthComponent* const Vida = Hit.GetActor()->FindComponentByClass<UHealthComponent>())
		{
			OnTargetHit.Broadcast(Hit.GetActor(), Vida->IsDead());
		}
	}

#if ENABLE_DRAW_DEBUG
	if (bDrawDebugTrace)
	{
		const FVector Destino = bImpacto ? Hit.ImpactPoint : Fin;
		DrawDebugLine(World, Inicio, Destino, FColor(255, 70, 40), false, 0.35f, 0, 1.5f);
		if (bImpacto)
		{
			DrawDebugPoint(World, Hit.ImpactPoint, 9.0f, FColor(255, 190, 60), false, 0.35f);
		}
	}
#endif

	BP_OnFired(Hit, bImpacto);
	OnWeaponFired.Broadcast(Hit, bImpacto);
	return true;
}

float AWeaponBase::GetCooldownRemaining() const
{
	const UWorld* const World = GetWorld();
	if (World == nullptr || !bOverheated)
	{
		return 0.0f;
	}

	return World->GetTimerManager().GetTimerRemaining(RelojEnfriado);
}

void AWeaponBase::Enfriar()
{
	ShotsFired = 0;
	bOverheated = false;
	BP_OnCooled();
	OnHeatChanged.Broadcast(ShotsFired, ShotsBeforeOverheat, bOverheated);
}
