// Space Mount - Systems/Combat

#include "Systems/Combat/WeaponBase.h"

#include "Systems/Combat/DamageTypes.h"
#include "Systems/Combat/HealthComponent.h"
#include "Systems/Combat/DamageNumberActor.h"
#include "Systems/Combat/AimCameraComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/Texture2D.h"
#include "GameFramework/PlayerController.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/StaticMesh.h"
#include "UObject/ConstructorHelpers.h"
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

	// El rayo es un cilindro del motor, no un asset nuestro: /Engine/BasicShapes
	// esta siempre ahi y asi el arma no arrastra contenido que haya que crear
	// antes de poder disparar. Mide 100 cm de alto y 50 de radio, asi que la
	// escala de abajo lo lleva al grosor y al largo que toquen.
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cilindro(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));

	// Seis rayos fijos: uno por perdigon como mucho. El primero conserva el
	// nombre "Rayo" que ya tenian los Blueprints de arma.
	BeamMeshes.Reserve(MaxPerdigones);
	for (int32 i = 0; i < MaxPerdigones; ++i)
	{
		const FName Nombre = (i == 0) ? FName(TEXT("Rayo")) : FName(*FString::Printf(TEXT("Rayo_%d"), i));
		UStaticMeshComponent* const Rayo = CreateDefaultSubobject<UStaticMeshComponent>(Nombre);
		Rayo->SetupAttachment(MeshComponent);
		Rayo->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Rayo->SetGenerateOverlapEvents(false);
		Rayo->SetCastShadow(false);
		Rayo->SetHiddenInGame(true);
		// Que no se mueva con la mano: se coloca en coordenadas de mundo entre el
		// canyon y el impacto, y heredar la rotacion del arma lo torceria.
		Rayo->SetUsingAbsoluteLocation(true);
		Rayo->SetUsingAbsoluteRotation(true);
		Rayo->SetUsingAbsoluteScale(true);

		if (Cilindro.Succeeded())
		{
			Rayo->SetStaticMesh(Cilindro.Object);
		}

		BeamMeshes.Add(Rayo);
	}

	BeamMesh = BeamMeshes[0];

	MuzzleFlash = CreateDefaultSubobject<UPointLightComponent>(TEXT("Fogonazo"));
	MuzzleFlash->SetupAttachment(MeshComponent);
	MuzzleFlash->SetVisibility(false);
	MuzzleFlash->SetCastShadows(false);
	MuzzleFlash->SetAttenuationRadius(260.0f);
	MuzzleFlash->SetIntensity(9000.0f);

	ImpactFlash = CreateDefaultSubobject<UPointLightComponent>(TEXT("Impacto"));
	ImpactFlash->SetupAttachment(MeshComponent);
	ImpactFlash->SetVisibility(false);
	ImpactFlash->SetCastShadows(false);
	ImpactFlash->SetAttenuationRadius(200.0f);
	ImpactFlash->SetIntensity(5000.0f);
	ImpactFlash->SetUsingAbsoluteLocation(true);
}

void AWeaponBase::BeginPlay()
{
	Super::BeginPlay();

	// Una instancia dinamica y no el material tal cual: asi las cuatro armas
	// comparten un material y cada una pinta su rayo de su color sin crear una
	// instancia por arma a mano. Si el material no esta puesto, el cilindro se
	// queda con el gris del motor, que es feo pero no rompe nada.
	if (!BeamMaterial.IsNull())
	{
		if (UMaterialInterface* const Base = BeamMaterial.LoadSynchronous())
		{
			MaterialRayo = UMaterialInstanceDynamic::Create(Base, this);
			if (MaterialRayo != nullptr)
			{
				MaterialRayo->SetVectorParameterValue(TEXT("Color"), BeamColor);

				for (const TObjectPtr<UStaticMeshComponent>& Rayo : BeamMeshes)
				{
					if (Rayo != nullptr)
					{
						Rayo->SetMaterial(0, MaterialRayo);
					}
				}
			}
		}
	}
}

void AWeaponBase::MostrarRayo(int32 Indice, const FVector& Desde, const FVector& Hasta, bool bImpacto)
{
	UWorld* const World = GetWorld();
	if (World == nullptr || !BeamMeshes.IsValidIndex(Indice))
	{
		return;
	}

	UStaticMeshComponent* const Rayo = BeamMeshes[Indice];

	const FVector Delta = Hasta - Desde;
	const float Largo = Delta.Size();

	if (Rayo != nullptr && Largo > 1.0f)
	{
		// El cilindro del motor tiene su eje en Z y su origen en el CENTRO, asi
		// que va al punto medio, mirando al blanco. FindBetweenNormals da la
		// rotacion que lleva Z a la direccion del disparo; componerla con la
		// rotacion del actor seria el error de siempre, porque la malla se
		// coloca en mundo.
		const FVector Direccion = Delta / Largo;
		Rayo->SetWorldLocation(Desde + Delta * 0.5f);
		Rayo->SetWorldRotation(FQuat::FindBetweenNormals(FVector::UpVector, Direccion));
		Rayo->SetWorldScale3D(FVector(BeamRadius / 50.0f, BeamRadius / 50.0f, Largo / 100.0f));
		Rayo->SetHiddenInGame(false);
	}

	// El fogonazo y el chispazo son UNO por disparo, no uno por perdigon: los
	// seis perdigones salen del mismo canyon, y seis luces en el mismo punto
	// queman la imagen sin que se vea ninguna diferencia.
	if (Indice == 0)
	{
		if (MuzzleFlash != nullptr)
		{
			MuzzleFlash->SetWorldLocation(Desde);
			MuzzleFlash->SetLightColor(BeamColor);
			MuzzleFlash->SetVisibility(true);
		}

		if (ImpactFlash != nullptr)
		{
			// Sin impacto no hay chispazo: un tiro al vacio no ilumina nada, y
			// encenderlo al final del alcance pondria una luz suelta en el aire.
			if (bImpacto)
			{
				ImpactFlash->SetWorldLocation(Hasta);
				ImpactFlash->SetLightColor(BeamColor);
				ImpactFlash->SetVisibility(true);
			}
			else
			{
				ImpactFlash->SetVisibility(false);
			}
		}
	}

	// Un temporizador y no un Tick: el arma no tiene nada que hacer entre que
	// el rayo se enciende y se apaga.
	World->GetTimerManager().SetTimer(RelojRayo, this, &AWeaponBase::ApagarRayo, BeamLifetime, false);
}

void AWeaponBase::ApagarRayo()
{
	for (const TObjectPtr<UStaticMeshComponent>& Rayo : BeamMeshes)
	{
		if (Rayo != nullptr)
		{
			Rayo->SetHiddenInGame(true);
		}
	}
	if (MuzzleFlash != nullptr)
	{
		MuzzleFlash->SetVisibility(false);
	}
	if (ImpactFlash != nullptr)
	{
		ImpactFlash->SetVisibility(false);
	}
}

bool AWeaponBase::CanFire() const
{
	const UWorld* const World = GetWorld();
	if (World == nullptr)
	{
		return false;
	}

	// Sobrecalentada no dispara, por mucho que haya pasado la cadencia.
	if (bRecargando)
	{
		return false;
	}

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

	// Un trazo por perdigon. El calor, el retroceso y la cadencia ya han
	// pasado una vez arriba: lo de aqui abajo es lo que se repite.
	const int32 Trazos = FMath::Clamp(PelletsPerShot, 1, MaxPerdigones);

	FHitResult Primero;
	bool bAlgunImpacto = false;

	for (int32 i = 0; i < Trazos; ++i)
	{
		FHitResult HitPerdigon;
		const bool bEste = Perdigon(Shooter, PuntoMira, i, HitPerdigon);
		if (bEste && !bAlgunImpacto)
		{
			// El primero que acierta es el que se le cuenta al Blueprint: con
			// perdigones, el ultimo podria ser el que fallo.
			Primero = HitPerdigon;
		}
		bAlgunImpacto = bAlgunImpacto || bEste;
	}

	Retroceder(Shooter);

	BP_OnFired(Primero, bAlgunImpacto);
	OnWeaponFired.Broadcast(Primero, bAlgunImpacto);
	return true;
}

void AWeaponBase::Retroceder(AActor* Shooter)
{
	APawn* const Peon = Cast<APawn>(Shooter);
	if (Peon == nullptr)
	{
		return;
	}

	// Solo un mando de jugador: a la IA le sobra con su dispersion, y subirle
	// la punteria seria ayudarla a fallar dos veces por el mismo motivo.
	if (APlayerController* const Mando = Cast<APlayerController>(Peon->GetController()))
	{
		if (RecoilPitch > 0.0f)
		{
			// Negativo sube la punteria: AddPitchInput positivo mira hacia
			// abajo con la configuracion por defecto del motor.
			Mando->AddPitchInput(-RecoilPitch * FMath::FRandRange(0.75f, 1.25f));
		}
		if (RecoilYaw > 0.0f)
		{
			Mando->AddYawInput(RecoilYaw * FMath::FRandRange(-1.0f, 1.0f));
		}
	}

	if (CameraKick > 0.0f)
	{
		if (UAimCameraComponent* const Camara = Peon->FindComponentByClass<UAimCameraComponent>())
		{
			Camara->Golpe(CameraKick);
		}
	}
}

bool AWeaponBase::Perdigon(AActor* Shooter, const FVector& PuntoMira, int32 Indice, FHitResult& OutHit)
{
	UWorld* const World = GetWorld();
	if (World == nullptr)
	{
		return false;
	}

	FCollisionQueryParams Params(SCENE_QUERY_STAT(SpaceMountWeaponFire), /*bTraceComplex=*/true);
	Params.AddIgnoredActor(this);
	if (Shooter != nullptr)
	{
		Params.AddIgnoredActor(Shooter);
	}
	if (AActor* const Duenyo = GetOwner())
	{
		Params.AddIgnoredActor(Duenyo);
	}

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

	FHitResult& Hit = OutHit;
	const bool bImpacto = World->LineTraceSingleByChannel(Hit, Inicio, Fin, ECC_Visibility, Params);

	// El ternario directo no compila: TSubclassOf<UDamageType> y UClass* no
	// tienen un tipo comun que el compilador pueda elegir. Se decide antes.
	const TSubclassOf<UDamageType> TipoDano = (DamageTypeClass != nullptr)
		? DamageTypeClass
		: TSubclassOf<UDamageType>(UDamageType_Laser::StaticClass());

	if (bImpacto && Hit.GetActor() != nullptr)
	{
		// El multiplicador de zona lo pone la VICTIMA, no el arma: un disparo a
		// la cabeza vale 2,5 y a un brazo 0,6 le dispare quien le dispare. Se
		// pregunta ANTES de aplicar el dano, porque lo que se aplica ya es el
		// dano multiplicado: asi sigue habiendo un solo camino hacia la vida y
		// UHealthComponent no tiene que enterarse de que existen las zonas.
		UHealthComponent* const Vida = Hit.GetActor()->FindComponentByClass<UHealthComponent>();
		// La linea va del canyon al FINAL de la punteria, no al punto de impacto:
		// ese impacto cae sobre las capsulas gruesas del physics asset, asi que
		// el segmento se cortaba antes de llegar al cuerpo y un tiro a la cabeza
		// elegia el hombro. Medido: con la linea entera, diez de diez zonas bien.
		const float MultiZona = (Vida != nullptr) ? Vida->GetZoneMultiplierForShot(Inicio, Fin) : 1.0f;

		// La caida se mide al punto de impacto, no al final de la punteria: lo
		// que importa es lo lejos que esta el blanco, no hasta donde llegaba el
		// rayo si no hubiera dado en nada.
		const float Lejos = FVector::Dist(Inicio, Hit.ImpactPoint);
		const float CaidaDist = FactorDistancia(Lejos);
		const float DanyoFinal = Damage * MultiZona * CaidaDist;

		// ApplyPointDamage y no ApplyDamage: el punto de impacto y la normal son
		// lo que quieren el decal de quemadura y el dano por zona.
		UGameplayStatics::ApplyPointDamage(
			Hit.GetActor(),
			DanyoFinal,
			(Fin - Inicio).GetSafeNormal(),
			Hit,
			Shooter != nullptr ? Shooter->GetInstigatorController() : nullptr,
			this,
			TipoDano);

		UE_LOG(LogSpaceMountWeapon, Verbose, TEXT("Disparo de %s a %s en '%s': %.0f x%.2f zona x%.2f dist (%.0f cm) = %.0f de dano."),
			*GetNameSafe(this), *GetNameSafe(Hit.GetActor()), *Hit.BoneName.ToString(),
			Damage, MultiZona, CaidaDist, Lejos, DanyoFinal);

		// El marcador de impacto solo se enciende con lo que tiene vida: acertar
		// a una caja no es acertar a nadie. Se lee DESPUES de aplicar el dano,
		// asi que IsDead ya recoge el disparo que mata.
		if (Vida != nullptr)
		{
			OnTargetHit.Broadcast(Hit.GetActor(), Vida->IsDead(), MultiZona);

			// El numero sale un poco por delante del impacto, hacia quien
			// dispara: puesto justo en la superficie, el cuerpo del enemigo lo
			// tapa a medias en cuanto el tiro entra de lado.
			if (bShowDamageNumbers && DamageNumberClass != nullptr)
			{
				const FVector Lugar = Hit.ImpactPoint + (Inicio - Hit.ImpactPoint).GetSafeNormal() * 22.0f;
				ADamageNumberActor::Mostrar(this, DamageNumberClass, Lugar, DanyoFinal, MultiZona, Vida->IsDead());
			}
		}
	}

	// El rayo que se ve de verdad. Antes esto era solo DrawDebugLine, que no
	// sale en una compilacion de juego y ademas se dibuja plano encima de todo.
	const FVector Destino = bImpacto ? Hit.ImpactPoint : Fin;
	MostrarRayo(Indice, Inicio, Destino, bImpacto);

#if ENABLE_DRAW_DEBUG
	if (bDrawDebugTrace)
	{
		DrawDebugLine(World, Inicio, Destino, FColor(255, 70, 40), false, 0.35f, 0, 1.5f);
		if (bImpacto)
		{
			DrawDebugPoint(World, Hit.ImpactPoint, 9.0f, FColor(255, 190, 60), false, 0.35f);
		}
	}
#endif

	return bImpacto;
}

UTexture2D* AWeaponBase::GetHudSilhouette() const
{
	// Sincrona y no asincrona: el medidor se repinta en el fotograma en que
	// desenfundas, no un rato despues, que es la misma razon por la que el
	// pickup carga su malla asi.
	return HudSilhouette.IsNull() ? nullptr : HudSilhouette.LoadSynchronous();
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

FWeaponStats AWeaponBase::GetStats() const
{
	FWeaponStats S;
	S.Damage = Damage;
	S.FireInterval = FireInterval;
	S.PelletsPerShot = PelletsPerShot;
	S.SpreadDegrees = SpreadDegrees;
	S.EffectiveRange = EffectiveRange;
	S.Range = Range;
	S.MinDamageFraction = MinDamageFraction;
	S.ShotsBeforeOverheat = ShotsBeforeOverheat;
	S.ReloadTime = ReloadTime;
	S.CooldownTime = CooldownTime;
	S.RecoilPitch = RecoilPitch;
	S.RecoilYaw = RecoilYaw;
	return S;
}

FWeaponStats AWeaponBase::GetStatsOfClass(TSubclassOf<AWeaponBase> Clase)
{
	if (Clase == nullptr)
	{
		return FWeaponStats();
	}

	const AWeaponBase* const Modelo = Clase->GetDefaultObject<AWeaponBase>();
	return Modelo != nullptr ? Modelo->GetStats() : FWeaponStats();
}

void AWeaponBase::ApplyStatsToClass(TSubclassOf<AWeaponBase> Clase, const FWeaponStats& Nuevos)
{
	if (Clase == nullptr)
	{
		return;
	}

	AWeaponBase* const Modelo = Clase->GetDefaultObject<AWeaponBase>();
	if (Modelo == nullptr)
	{
		return;
	}

	Modelo->Damage = FMath::Max(0.0f, Nuevos.Damage);
	Modelo->FireInterval = FMath::Max(0.0f, Nuevos.FireInterval);
	Modelo->PelletsPerShot = FMath::Clamp(Nuevos.PelletsPerShot, 1, MaxPerdigones);
	Modelo->SpreadDegrees = FMath::Max(0.0f, Nuevos.SpreadDegrees);
	Modelo->EffectiveRange = FMath::Max(50.0f, Nuevos.EffectiveRange);
	Modelo->Range = FMath::Max(Modelo->EffectiveRange, Nuevos.Range);
	Modelo->MinDamageFraction = FMath::Clamp(Nuevos.MinDamageFraction, 0.0f, 1.0f);
	Modelo->ShotsBeforeOverheat = FMath::Max(0, Nuevos.ShotsBeforeOverheat);
	Modelo->ReloadTime = FMath::Max(0.0f, Nuevos.ReloadTime);
	Modelo->CooldownTime = FMath::Max(0.0f, Nuevos.CooldownTime);
	Modelo->RecoilPitch = Nuevos.RecoilPitch;
	Modelo->RecoilYaw = Nuevos.RecoilYaw;

	// Los perdigones se acotan a MaxPerdigones porque cada uno tiene su
	// cilindro de rayo y los seis se crean en el constructor: pedir mas desde
	// el panel dejaria disparos sin haz.
}

float AWeaponBase::FactorDistancia(float Distancia) const
{
	if (Distancia <= EffectiveRange || Range <= EffectiveRange)
	{
		return 1.0f;
	}

	const float T = FMath::Clamp((Distancia - EffectiveRange) / (Range - EffectiveRange), 0.0f, 1.0f);
	return FMath::Lerp(1.0f, FMath::Clamp(MinDamageFraction, 0.0f, 1.0f), T);
}

bool AWeaponBase::TryReload()
{
	UWorld* const World = GetWorld();
	if (World == nullptr || bOverheated || bRecargando || ShotsFired <= 0)
	{
		return false;
	}

	bRecargando = true;
	World->GetTimerManager().SetTimer(RelojRecarga, this, &AWeaponBase::AcabarRecarga, ReloadTime, false);
	OnReloadChanged.Broadcast(true, ReloadTime);
	return true;
}

void AWeaponBase::AcabarRecarga()
{
	bRecargando = false;
	ShotsFired = 0;

	// Los dos avisos, y en este orden: primero que la purga acabo y luego el
	// calor a cero, para que el HUD no pinte un instante con el medidor ya
	// vacio y el cartel de RECARGANDO todavia puesto.
	OnReloadChanged.Broadcast(false, 0.0f);
	OnHeatChanged.Broadcast(ShotsFired, ShotsBeforeOverheat, bOverheated);
}

float AWeaponBase::GetReloadRemaining() const
{
	const UWorld* const World = GetWorld();
	if (World == nullptr || !bRecargando)
	{
		return 0.0f;
	}

	return World->GetTimerManager().GetTimerRemaining(RelojRecarga);
}

void AWeaponBase::Enfriar()
{
	ShotsFired = 0;
	bOverheated = false;

	// Una purga a medias no sobrevive al enfriado: si llegaste al tope
	// mientras purgabas, manda el tope.
	if (bRecargando)
	{
		bRecargando = false;
		GetWorldTimerManager().ClearTimer(RelojRecarga);
		OnReloadChanged.Broadcast(false, 0.0f);
	}
	BP_OnCooled();
	OnHeatChanged.Broadcast(ShotsFired, ShotsBeforeOverheat, bOverheated);
}
