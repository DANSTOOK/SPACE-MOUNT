// Space Mount - Systems/Combat

#include "Systems/Combat/HealthComponent.h"

#include "GameFramework/Actor.h"
#include "GameFramework/DamageType.h"
#include "Components/PrimitiveComponent.h"
#include "Components/SkeletalMeshComponent.h"

DEFINE_LOG_CATEGORY_STATIC(LogSpaceMountCombat, Log, All);

UHealthComponent::UHealthComponent()
{
	// Regla del proyecto: nada de Tick. La vida cambia por eventos.
	PrimaryComponentTick.bCanEverTick = false;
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
		Owner->OnTakeAnyDamage.AddDynamic(this, &UHealthComponent::HandleAnyDamage);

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

	// Solo la raiz y la malla esqueletica, no todo lo que cuelgue del actor:
	// poner a bloquear una esfera de deteccion la convertiria en pared para el
	// laser y los disparos se pararian a metro y medio del enemigo.
	TArray<UPrimitiveComponent*> Piezas;
	if (UPrimitiveComponent* const Raiz = Cast<UPrimitiveComponent>(Duenyo->GetRootComponent()))
	{
		Piezas.Add(Raiz);
	}

	TArray<USkeletalMeshComponent*> Mallas;
	Duenyo->GetComponents<USkeletalMeshComponent>(Mallas, /*bIncludeFromChildActors=*/false);
	Piezas.Append(Mallas);

	for (UPrimitiveComponent* const Pieza : Piezas)
	{
		if (Pieza == nullptr || Pieza->GetCollisionEnabled() == ECollisionEnabled::NoCollision)
		{
			continue;
		}

		Pieza->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	}
}
