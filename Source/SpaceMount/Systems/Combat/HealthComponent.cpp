// Space Mount - Systems/Combat

#include "Systems/Combat/HealthComponent.h"

#include "GameFramework/Actor.h"
#include "GameFramework/DamageType.h"
#include "Components/PrimitiveComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkinnedAsset.h"

DEFINE_LOG_CATEGORY_STATIC(LogSpaceMountCombat, Log, All);

UHealthComponent::UHealthComponent()
{
	// Regla del proyecto: nada de Tick. La vida cambia por eventos.
	PrimaryComponentTick.bCanEverTick = false;

	// La tabla por defecto, con los nombres de hueso de Unreal que ya usa
	// SK_Astronaut_Skeleton. Solo se listan las CABECERAS de cada familia: el
	// resto se hereda subiendo por el esqueleto, asi que "hand_r" cubre los
	// dedos y "calf_l" cubre el pie y la punta.
	ZoneMultipliers.Add(TEXT("head"), 2.5f);
	ZoneMultipliers.Add(TEXT("neck_01"), 1.8f);
	ZoneMultipliers.Add(TEXT("spine_01"), 1.0f);
	ZoneMultipliers.Add(TEXT("pelvis"), 1.0f);
	ZoneMultipliers.Add(TEXT("upperarm_l"), 0.6f);
	ZoneMultipliers.Add(TEXT("upperarm_r"), 0.6f);
	ZoneMultipliers.Add(TEXT("thigh_l"), 0.75f);
	ZoneMultipliers.Add(TEXT("thigh_r"), 0.75f);
	// La tabla no lleva solo las cabezas de familia: como la zona se decide
	// por cercania al punto de impacto, cuantos mas huesos listados, mas fina
	// es la decision. Con solo ocho, un tiro a la mano caia en el muslo.
	ZoneMultipliers.Add(TEXT("spine_02"), 1.0f);
	ZoneMultipliers.Add(TEXT("spine_03"), 1.0f);
	ZoneMultipliers.Add(TEXT("lowerarm_l"), 0.6f);
	ZoneMultipliers.Add(TEXT("lowerarm_r"), 0.6f);
	ZoneMultipliers.Add(TEXT("hand_l"), 0.5f);
	ZoneMultipliers.Add(TEXT("hand_r"), 0.5f);
	ZoneMultipliers.Add(TEXT("calf_l"), 0.75f);
	ZoneMultipliers.Add(TEXT("calf_r"), 0.75f);
	ZoneMultipliers.Add(TEXT("foot_l"), 0.5f);
	ZoneMultipliers.Add(TEXT("foot_r"), 0.5f);
}

FName UHealthComponent::GetZoneBoneForShot(const FVector& Desde, const FVector& Hasta) const
{
	const AActor* const Duenyo = GetOwner();
	USkeletalMeshComponent* const Malla = (Duenyo != nullptr)
		? Duenyo->FindComponentByClass<USkeletalMeshComponent>()
		: nullptr;

	if (Malla == nullptr)
	{
		return NAME_None;
	}

	// La zona la decide la LINEA del disparo, no el punto de impacto. Es la
	// unica medida que no depende de la geometria de colision, y esa aqui es
	// mala: el physics asset que genero el import tiene dos capsulas enormes,
	// asi que el trazo devuelve «spine_03» tanto en la cabeza como en la mano
	// y el punto de impacto cae sobre esas capsulas, no sobre el cuerpo
	// —apuntando a la cabeza el hueso mas cercano al impacto salia
	// «clavicle_l»—. La colision por poligono tampoco vale: probada, deja de
	// acertar del todo. El rayo, en cambio, pasa a dos centimetros del hueso
	// al que apuntas y a treinta de los demas.
	//
	// Cuando el physics asset tenga un cuerpo por hueso, esto sigue valiendo.
	const FVector Direccion = Hasta - Desde;
	const float LargoCuadrado = Direccion.SizeSquared();

	const int32 Total = Malla->GetNumBones();
	float MejorDistancia = TNumericLimits<float>::Max();
	FName Cercano = NAME_None;
	for (int32 Indice = 0; Indice < Total; ++Indice)
	{
		const FName Nombre = Malla->GetBoneName(Indice);
		const FVector Hueso = Malla->GetBoneLocation(Nombre, EBoneSpaces::WorldSpace);

		// Distancia del hueso al SEGMENTO, no a la recta: asi un hueso que
		// queda por detras del impacto no se lleva el tiro.
		float Distancia;
		if (LargoCuadrado <= KINDA_SMALL_NUMBER)
		{
			Distancia = FVector::DistSquared(Hueso, Desde);
		}
		else
		{
			const float T = FMath::Clamp(FVector::DotProduct(Hueso - Desde, Direccion) / LargoCuadrado, 0.0f, 1.0f);
			Distancia = FVector::DistSquared(Hueso, Desde + Direccion * T);
		}

		if (Distancia < MejorDistancia)
		{
			MejorDistancia = Distancia;
			Cercano = Nombre;
		}
	}

	return Cercano;
}

float UHealthComponent::GetZoneMultiplierForShot(const FVector& Desde, const FVector& Hasta) const
{
	return GetZoneMultiplier(GetZoneBoneForShot(Desde, Hasta));
}

float UHealthComponent::GetZoneMultiplier(FName Bone) const
{
	if (Bone.IsNone() || ZoneMultipliers.Num() == 0)
	{
		return 1.0f;
	}

	if (const float* const Exacto = ZoneMultipliers.Find(Bone))
	{
		return *Exacto;
	}

	// El hueso no esta listado: subir por el esqueleto hasta dar con un
	// antepasado que si lo este. Sin esto habria que escribir los 27 huesos a
	// mano, y el dia que el rig gane dedos nuevos la tabla se quedaria corta
	// en silencio: un disparo a la falange no contaria como mano.
	const AActor* const Duenyo = GetOwner();
	const USkeletalMeshComponent* const Malla = (Duenyo != nullptr)
		? Duenyo->FindComponentByClass<USkeletalMeshComponent>()
		: nullptr;

	if (Malla == nullptr || Malla->GetSkinnedAsset() == nullptr)
	{
		return 1.0f;
	}

	const FReferenceSkeleton& Esqueleto = Malla->GetSkinnedAsset()->GetRefSkeleton();
	int32 Indice = Esqueleto.FindBoneIndex(Bone);

	// El tope de vueltas no es paranoia: un esqueleto con un ciclo colgaria el
	// juego aqui, y el coste de la guarda es un entero.
	int32 Vueltas = 0;
	while (Indice != INDEX_NONE && Vueltas++ < 64)
	{
		Indice = Esqueleto.GetParentIndex(Indice);
		if (Indice == INDEX_NONE)
		{
			break;
		}

		if (const float* const DelPadre = ZoneMultipliers.Find(Esqueleto.GetBoneName(Indice)))
		{
			return *DelPadre;
		}
	}

	return 1.0f;
}

void UHealthComponent::BeginPlay()
{
	Super::BeginPlay();

	CurrentHealth = (StartingHealth >= 0.0f)
		? FMath::Clamp(StartingHealth, 0.0f, MaxHealth)
		: MaxHealth;

	bIsDead = CurrentHealth <= 0.0f;

	if (AActor* const Owner = GetOwner())
	{
		// Engancharse aqui, y no sobrescribir TakeDamage, es lo que permite que
		// cualquier actor gane vida con solo anyadir el componente.
		if (!Owner->OnTakeAnyDamage.IsAlreadyBound(this, &UHealthComponent::HandleAnyDamage))
		{
			Owner->OnTakeAnyDamage.AddDynamic(this, &UHealthComponent::HandleAnyDamage);
		}

		if (bMakeOwnerHittable)
		{
			HacerAlcanzable(Owner);
		}
	}

	// Un aviso de salida para que la UI pinte el valor inicial sin preguntarlo:
	// el widget se suscribe en su Construct y si no, se queda en blanco hasta
	// el primer golpe.
	OnHealthChanged.Broadcast(CurrentHealth, MaxHealth, 0.0f, nullptr);
}

void UHealthComponent::SetMaxHealth(float NewMaxHealth)
{
	MaxHealth = FMath::Max(NewMaxHealth, 1.0f);

	// Sin empezar la partida no hay vida que tocar: la rellena BeginPlay.
	if (!HasBegunPlay())
	{
		return;
	}

	CurrentHealth = FMath::Min(CurrentHealth, MaxHealth);
	OnHealthChanged.Broadcast(CurrentHealth, MaxHealth, 0.0f, nullptr);
}

float UHealthComponent::GetHealthPercent() const
{
	return (MaxHealth > 0.0f) ? FMath::Clamp(CurrentHealth / MaxHealth, 0.0f, 1.0f) : 0.0f;
}

void UHealthComponent::HandleAnyDamage(AActor* DamagedActor, float Damage,
	const UDamageType* DamageType, AController* InstigatedBy, AActor* DamageCauser)
{
	// Un cadaver no vuelve a recibir dano: sin esto, varios disparos en el mismo
	// fotograma disparan OnDeath varias veces y el botin sale repetido.
	if (bIsDead || Damage <= 0.0f)
	{
		return;
	}

	// La inmunidad va DESPUES de la guarda del cadaver y ANTES de tocar la
	// vida, asi que un disparo durante la gracia no cuenta para nada: ni baja
	// la barra, ni suena BP_OnDamaged, ni cuenta como acierto.
	if (IsInvulnerable())
	{
		return;
	}

	SetHealth(CurrentHealth - Damage, -Damage, DamageType, DamageCauser);
	BP_OnDamaged(Damage, DamageType, DamageCauser);

	if (CurrentHealth <= 0.0f)
	{
		HandleDeath(DamageCauser);
	}
}

float UHealthComponent::Heal(float Amount)
{
	// Curar a un muerto no es resucitar: eso es ResetHealth, y es explicito a
	// proposito para que nadie reviva por accidente con un botiquin.
	if (bIsDead || Amount <= 0.0f)
	{
		return 0.0f;
	}

	const float Antes = CurrentHealth;
	SetHealth(CurrentHealth + Amount, 0.0f, nullptr, nullptr);

	const float Curado = CurrentHealth - Antes;
	if (Curado > 0.0f)
	{
		OnHealthChanged.Broadcast(CurrentHealth, MaxHealth, Curado, nullptr);
	}
	return Curado;
}

float UHealthComponent::HealByFraction(float Fraction)
{
	return Heal(MaxHealth * FMath::Max(0.0f, Fraction));
}

void UHealthComponent::Kill(AActor* Killer)
{
	if (bIsDead)
	{
		return;
	}

	SetHealth(0.0f, -CurrentHealth, nullptr, Killer);
	HandleDeath(Killer);
}

void UHealthComponent::ResetHealth()
{
	bIsDead = false;
	SetHealth(MaxHealth, MaxHealth - CurrentHealth, nullptr, nullptr);
	OnHealthChanged.Broadcast(CurrentHealth, MaxHealth, 0.0f, nullptr);
}

void UHealthComponent::SetHealth(float NewHealth, float Delta, const UDamageType* DamageType, AActor* Causer)
{
	const float Clamped = FMath::Clamp(NewHealth, 0.0f, MaxHealth);
	if (FMath::IsNearlyEqual(Clamped, CurrentHealth))
	{
		return;
	}

	CurrentHealth = Clamped;

	// Heal reemite el suyo con el delta real, asi que aqui solo se avisa del
	// dano; de lo contrario la UI recibiria dos avisos por curacion.
	if (Delta < 0.0f)
	{
		OnHealthChanged.Broadcast(CurrentHealth, MaxHealth, Delta, DamageType);
	}
}

void UHealthComponent::SetInvulnerableFor(float Seconds)
{
	const UWorld* const Mundo = GetWorld();
	if (Mundo == nullptr)
	{
		return;
	}

	if (Seconds <= 0.0f)
	{
		InvulnerableUntil = -1.0f;
		return;
	}

	// Se toma el maximo para que dos gracias solapadas no acorten la primera:
	// morir dos veces seguidas no puede dejarte con menos proteccion.
	InvulnerableUntil = FMath::Max(InvulnerableUntil, Mundo->GetTimeSeconds() + Seconds);
}

bool UHealthComponent::IsInvulnerable() const
{
	const UWorld* const Mundo = GetWorld();
	return Mundo != nullptr && InvulnerableUntil > 0.0f && Mundo->GetTimeSeconds() < InvulnerableUntil;
}

void UHealthComponent::HandleDeath(AActor* Killer)
{
	if (bIsDead)
	{
		return;
	}

	bIsDead = true;

	UE_LOG(LogSpaceMountCombat, Log, TEXT("%s ha muerto (lo mato %s)."),
		*GetNameSafe(GetOwner()), *GetNameSafe(Killer));

	if (bDisableCollisionOnDeath)
	{
		if (AActor* const Owner = GetOwner())
		{
			Owner->SetActorEnableCollision(false);
		}
	}

	// El Blueprint primero (animacion de caida, sonido) y el delegado despues,
	// para que quien escuche la muerte vea al actor ya en su estado final.
	BP_OnDied(Killer);
	OnDeath.Broadcast(Killer);
}

void UHealthComponent::HacerAlcanzable(AActor* Duenyo)
{
	if (Duenyo == nullptr)
	{
		return;
	}

	UPrimitiveComponent* const Raiz = Cast<UPrimitiveComponent>(Duenyo->GetRootComponent());

	TArray<USkeletalMeshComponent*> Mallas;
	Duenyo->GetComponents<USkeletalMeshComponent>(Mallas, /*bIncludeFromChildActors=*/false);
	USkeletalMeshComponent* Malla = nullptr;
	for (USkeletalMeshComponent* const Candidata : Mallas)
	{
		if (Candidata != nullptr && Candidata->GetSkinnedAsset() != nullptr)
		{
			Malla = Candidata;
			break;
		}
	}

	if (Malla != nullptr)
	{
		// Quien recibe el disparo es la MALLA, no la capsula. Un trazo que
		// choca con la capsula vuelve con BoneName vacio: medido en PIE, los
		// siete huesos que probe devolvieron «None», asi que el multiplicador
		// por zona salia x1 siempre y un tiro en la cabeza quitaba lo mismo
		// que uno en el pie. Contra la malla el trazo usa los cuerpos del
		// physics asset, y cada cuerpo lleva el nombre de su hueso.
		if (Malla->GetCollisionEnabled() == ECollisionEnabled::NoCollision)
		{
			Malla->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		}
		Malla->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);

		// Y la capsula se aparta del canal de visibilidad. Si bloquea, es ella
		// la que para el rayo y la malla no llega a verse nunca: envuelve al
		// cuerpo entero. Lo que importaba —que al jugador se le pueda
		// disparar, que el perfil Pawn impedia— lo cumple ya la malla.
		if (Raiz != nullptr && Raiz != Malla)
		{
			Raiz->SetCollisionResponseToChannel(ECC_Visibility, ECR_Ignore);
		}
		return;
	}

	// Sin malla esqueletica —una caja, un dron, una torreta— manda la raiz:
	// es lo unico que hay que acertar, y ahi no hay zonas que distinguir.
	if (Raiz != nullptr && Raiz->GetCollisionEnabled() != ECollisionEnabled::NoCollision)
	{
		Raiz->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	}
}

void UHealthComponent::RestoreHealth(float NewHealth)
{
	CurrentHealth = FMath::Clamp(NewHealth, 0.0f, MaxHealth);
	bIsDead = CurrentHealth <= 0.0f;

	// Se escribe el miembro directamente en vez de pasar por SetHealth porque
	// ese camino es el del danyo: dispara OnDamaged, el hitmarker y la muerte.
	// Cargar con 37 de vida no es haber recibido 63 de golpe.
	OnHealthChanged.Broadcast(CurrentHealth, MaxHealth, 0.0f, nullptr);
}
