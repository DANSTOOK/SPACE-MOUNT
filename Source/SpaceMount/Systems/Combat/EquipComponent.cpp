// Space Mount - Systems/Combat

#include "Systems/Combat/EquipComponent.h"

#include "Systems/Combat/WeaponBase.h"
#include "Systems/Inventory/InventoryComponent.h"
#include "Systems/Inventory/ItemDataAsset.h"
#include "Systems/Combat/HealthComponent.h"
#include "Systems/Combat/AimCameraComponent.h"

#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/Actor.h"
#include "Engine/World.h"

DEFINE_LOG_CATEGORY_STATIC(LogSpaceMountEquip, Log, All);

UEquipComponent::UEquipComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UEquipComponent::BeginPlay()
{
	Super::BeginPlay();

	AActor* const Owner = GetOwner();
	if (Owner == nullptr)
	{
		return;
	}

	Inventory = Owner->FindComponentByClass<UInventoryComponent>();
	if (Inventory == nullptr)
	{
		UE_LOG(LogSpaceMountEquip, Warning,
			TEXT("%s tiene UEquipComponent pero no UInventoryComponent: no hay barra que escuchar."),
			*GetNameSafe(Owner));
		return;
	}

	Inventory->OnHotbarSelectionChanged.AddDynamic(this, &UEquipComponent::HandleHotbarChanged);
	// Tambien hay que escuchar el inventario entero: si tiras el arma que llevas
	// en la mano, la ranura no cambia de numero pero el objeto ya no es tuyo.
	Inventory->OnInventoryUpdated.AddDynamic(this, &UEquipComponent::HandleInventoryUpdated);

	RefreshFromHotbar();
}

void UEquipComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (Inventory != nullptr)
	{
		Inventory->OnHotbarSelectionChanged.RemoveDynamic(this, &UEquipComponent::HandleHotbarChanged);
		Inventory->OnInventoryUpdated.RemoveDynamic(this, &UEquipComponent::HandleInventoryUpdated);
	}

	DestroyEquipped();
	Super::EndPlay(EndPlayReason);
}

USceneComponent* UEquipComponent::GetAttachParent() const
{
	AActor* const Owner = GetOwner();
	if (Owner == nullptr)
	{
		return nullptr;
	}

	// Por clase y no por nombre: asi vale para el personaje y para un enemigo
	// con otra jerarquia de componentes.
	return Owner->FindComponentByClass<USkeletalMeshComponent>();
}

void UEquipComponent::HandleHotbarChanged(int32 SlotIndex, UItemDataAsset* Item)
{
	RefreshFromHotbar();
}

void UEquipComponent::HandleInventoryUpdated()
{
	// Primero: lo que llevo ya no esta en la mochila.
	if (EquippedItem != nullptr && Inventory != nullptr && !Inventory->HasItem(EquippedItem->ItemID))
	{
		DestroyEquipped();
	}

	// Y luego, el caso contrario: recoger un arma con esa ranura ya elegida no
	// cambia el numero de ranura, asi que sin esto el arma no salia a la mano
	// hasta cambiar de ranura y volver. RefreshFromHotbar no hace nada si ya
	// esta puesta lo correcto, asi que llamarla siempre sale gratis.
	RefreshFromHotbar();
}

void UEquipComponent::RefreshFromHotbar()
{
	if (Inventory == nullptr)
	{
		return;
	}

	UItemDataAsset* const Elegido = Inventory->GetSelectedItem();

	// La misma de antes: ya esta preparada. Solo queda sacarla a la mano si
	// por lo que sea estaba guardada —recoger un arma con esa ranura ya
	// elegida llega por aqui, sin pasar por OnHotbarSelectionChanged.
	if (Elegido != nullptr && Elegido == EquippedItem && EquippedActor != nullptr)
	{
		if (!bDrawn)
		{
			Draw();
		}
		return;
	}

	// Ranura vacia o algo que no se empunya: guardar lo que hubiera. Si ademas
	// ya no esta en la mochila (se ha tirado o gastado), fuera del mundo: si no,
	// el arma se quedaba colgada de la cadera para siempre.
	if (Elegido == nullptr || Elegido->EquipActorClass.IsNull())
	{
		if (EquippedActor != nullptr)
		{
			if (EquippedItem != nullptr && !Inventory->HasItem(EquippedItem->ItemID))
			{
				if (bDrawn)
				{
					Holster();
				}
				DestroyEquipped();
			}
			else
			{
				Holster();
			}
		}
		return;
	}

	// Objeto empunyable distinto del actual: se cambia y SE SACA A LA MANO.
	//
	// Antes se quedaba en la cadera y solo salia al apuntar. La idea era que
	// el personaje no fuera por el mapa empunyando al pasar por esa ranura,
	// pero el efecto era peor que el problema: elegias un arma y no cambiaba
	// nada en pantalla, asi que no habia forma de saber cual llevabas sin
	// abrir la mochila. Ahora elegir es empunyar, con su montaje de
	// desenfundar y su pose de guardia, y apuntar solo hace el zoom.
	DestroyEquipped();
	Prepare(Elegido);
	if (EquippedActor != nullptr && !bDrawn)
	{
		Draw();
	}
}

bool UEquipComponent::TryDraw()
{
	if (EquippedActor == nullptr || bDrawn)
	{
		return false;
	}

	// La ranura elegida tiene que ser la del arma preparada. El blaster sigue
	// colgado de la cadera mientras llevas un botiquin en la mano, y sin esta
	// guarda apuntar lo sacaria aunque no sea lo que tienes elegido.
	if (Inventory == nullptr || Inventory->GetSelectedItem() != EquippedItem)
	{
		return false;
	}

	Draw();
	return true;
}

bool UEquipComponent::TryHolster()
{
	if (EquippedActor == nullptr || !bDrawn)
	{
		return false;
	}

	Holster();
	return true;
}

void UEquipComponent::Prepare(UItemDataAsset* Item)
{
	UWorld* const World = GetWorld();
	AActor* const Owner = GetOwner();
	if (World == nullptr || Owner == nullptr || Item == nullptr)
	{
		return;
	}

	USceneComponent* const Padre = GetAttachParent();
	if (Padre == nullptr)
	{
		UE_LOG(LogSpaceMountEquip, Warning,
			TEXT("%s no tiene malla esqueletica: no hay donde montar %s."),
			*GetNameSafe(Owner), *Item->ItemID.ToString());
		return;
	}

	if (EquippedActor == nullptr)
	{
		// Carga sincrona: el arma tiene que verse en el mismo fotograma en que
		// se elige la ranura. Es soft para no cargar las armas al arrancar.
		UClass* const Clase = Item->EquipActorClass.LoadSynchronous();
		if (Clase == nullptr)
		{
			UE_LOG(LogSpaceMountEquip, Warning, TEXT("%s: EquipActorClass no carga."),
				*Item->ItemID.ToString());
			return;
		}

		FActorSpawnParameters Params;
		Params.Owner = Owner;
		Params.Instigator = Owner->GetInstigator();
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

		EquippedActor = World->SpawnActor<AActor>(Clase, Owner->GetActorTransform(), Params);
		if (EquippedActor == nullptr)
		{
			return;
		}

		// Un solo cast, aqui y no en cada disparo. Un objeto que no sea arma
		// (linterna, escaner) se monta igual y deja EquippedWeapon a nulo.
		EquippedWeapon = Cast<AWeaponBase>(EquippedActor);
		EquippedItem = Item;

		// La UI escucha al componente, no al arma: el arma nace y muere con la
		// ranura y una suscripcion suya no sobreviviria al cambio.
		if (EquippedWeapon != nullptr)
		{
			EquippedWeapon->OnTargetHit.AddDynamic(this, &UEquipComponent::HandleTargetHit);
			EquippedWeapon->OnHeatChanged.AddDynamic(this, &UEquipComponent::HandleHeatChanged);
			// Pintar una vez al preparar: el HUD tiene que arrancar en frio y no
			// esperar al primer disparo para saber cuantos quedan.
			OnWeaponHeatChanged.Broadcast(EquippedWeapon->GetShotsFired(),
				EquippedWeapon->GetShotsBeforeOverheat(), EquippedWeapon->IsOverheated());
		}
	}

	EquippedActor->SetActorHiddenInGame(false);
	Holster();
}

void UEquipComponent::Draw()
{
	USceneComponent* const Padre = GetAttachParent();
	if (EquippedActor == nullptr || Padre == nullptr)
	{
		return;
	}

	// NotIncludingScale a proposito: con SnapToTarget el actor hereda la escala
	// del socket. Es el mismo fallo que hizo salir el casco cien veces mas
	// grande, y no hay razon para repetirlo.
	EquippedActor->AttachToComponent(Padre,
		FAttachmentTransformRules::SnapToTargetNotIncludingScale, HandSocketName);

	if (EquippedWeapon != nullptr)
	{
		// El hueso deja el origen de la malla en la muneca, y el origen del
		// blaster no esta en la empunyadura: sin corregir, el arma sale metida
		// dentro de la mano. La correccion vive en el arma porque cada una
		// agarra distinto; el componente solo la aplica.
		const FTransform& Agarre = EquippedWeapon->GetHandGripTransform();
		EquippedActor->SetActorRelativeLocation(Agarre.GetLocation());
		EquippedActor->SetActorRelativeRotation(Agarre.GetRotation());
	}

	EquippedActor->SetActorHiddenInGame(false);
	bDrawn = true;

	// El encuadre que pide el arma. Se manda desde aqui y no desde el Blueprint
	// del personaje porque aqui ya esta el arma a mano: un arma nueva solo
	// escribe su FOV y su brazo y la camara la obedece sin cablear nada.
	AplicarEncuadreDeArma();

	BP_OnDrawn(EquippedItem);
	OnEquippedChanged.Broadcast(EquippedItem, true);
}

void UEquipComponent::Holster()
{
	if (EquippedActor == nullptr)
	{
		return;
	}

	USceneComponent* const Padre = GetAttachParent();
	if (Padre != nullptr)
	{
		EquippedActor->AttachToComponent(Padre,
			FAttachmentTransformRules::SnapToTargetNotIncludingScale, HolsterSocketName);
		EquippedActor->SetActorRelativeLocation(FVector::ZeroVector);
		EquippedActor->SetActorRelativeRotation(FRotator::ZeroRotator);
	}

	const bool bEstaba = bDrawn;
	bDrawn = false;

	// Guardada el arma, la camara vuelve al encuadre del personaje.
	AplicarEncuadreDeArma();

	// Solo avisa si de verdad venia de estar fuera: si no, cada cambio de
	// ranura dispararia el montaje de guardar sin haber sacado nada.
	if (bEstaba)
	{
		BP_OnHolstered(EquippedItem);
		OnEquippedChanged.Broadcast(EquippedItem, false);
	}
}

int32 UEquipComponent::GetGripPoseIndex() const
{
	return EquippedWeapon != nullptr ? static_cast<int32>(EquippedWeapon->GetGripPose()) : 0;
}

void UEquipComponent::AplicarEncuadreDeArma()
{
	AActor* const Duenyo = GetOwner();
	if (Duenyo == nullptr)
	{
		return;
	}

	UAimCameraComponent* const Camara = Duenyo->FindComponentByClass<UAimCameraComponent>();
	if (Camara == nullptr)
	{
		return;
	}

	// Con el arma guardada se mandan ceros, que es lo que la camara entiende
	// por "manda el personaje". Asi enfundar deshace el zoom del arma sin que
	// haya que acordarse de guardar el valor anterior en ningun sitio.
	const bool bPide = bDrawn && EquippedWeapon != nullptr;
	Camara->SetWeaponFraming(
		bPide ? EquippedWeapon->GetAimFovOverride() : 0.0f,
		bPide ? EquippedWeapon->GetAimArmOverride() : 0.0f);
}

void UEquipComponent::DestroyEquipped()
{
	if (EquippedActor != nullptr)
	{
		EquippedActor->Destroy();
	}

	EquippedActor = nullptr;
	EquippedWeapon = nullptr;
	EquippedItem = nullptr;
	bDrawn = false;
}

bool UEquipComponent::FireEquipped()
{
	// Enfundada no dispara. Es la regla que da sentido a desenfundar.
	if (!bDrawn || EquippedWeapon == nullptr)
	{
		return false;
	}

	return EquippedWeapon->Fire(GetOwner());
}

bool UEquipComponent::UseSelectedItem()
{
	AActor* const Owner = GetOwner();
	if (Inventory == nullptr || Owner == nullptr)
	{
		return false;
	}

	UItemDataAsset* const Item = Inventory->GetSelectedItem();
	if (Item == nullptr || !Item->IsUsable())
	{
		return false;
	}

	float Efecto = 0.0f;

	if (Item->HealFraction > 0.0f)
	{
		UHealthComponent* const Vida = Owner->FindComponentByClass<UHealthComponent>();
		if (Vida == nullptr)
		{
			return false;
		}

		// Lo que ha curado DE VERDAD, no lo que prometia el objeto: con la vida
		// casi llena, un botiquin entero devuelve poco, y es ese numero el que
		// decide si se gasta.
		Efecto = Vida->HealByFraction(Item->HealFraction);
	}

	if (Efecto <= 0.0f)
	{
		UE_LOG(LogSpaceMountEquip, Verbose,
			TEXT("%s no hacia falta: no se gasta."), *Item->ItemID.ToString());
		return false;
	}

	if (Item->bConsumeOnUse)
	{
		FInventorySlot Gastado;
		Inventory->TakeFromSlot(Inventory->GetSelectedHotbarSlot(), 1, Gastado);
	}

	UE_LOG(LogSpaceMountEquip, Log, TEXT("Usado %s: +%.0f de vida."),
		*Item->ItemID.ToString(), Efecto);

	OnItemUsed.Broadcast(Item, Efecto);
	return true;
}

void UEquipComponent::HandleTargetHit(AActor* Blanco, bool bMortal, float MultiplicadorZona)
{
	OnHitConfirmed.Broadcast(Blanco, bMortal, MultiplicadorZona);
}

void UEquipComponent::HandleHeatChanged(int32 Disparos, int32 Tope, bool bSobrecalentada)
{
	OnWeaponHeatChanged.Broadcast(Disparos, Tope, bSobrecalentada);
}
