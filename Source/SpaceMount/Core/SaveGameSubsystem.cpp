// Space Mount - Core

#include "Core/SaveGameSubsystem.h"

#include "Core/SpaceMountSaveGame.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Systems/Combat/HealthComponent.h"
#include "Systems/Crafting/CraftingComponent.h"
#include "Systems/Inventory/InventoryComponent.h"
#include "Systems/Inventory/ItemDataAsset.h"
#include "Systems/Inventory/ItemRegistry.h"
#include "Systems/Inventory/PickupActorBase.h"
#include "Systems/Inventory/StorageContainerBase.h"
#include "TimerManager.h"

namespace
{
	/** Casillas -> lineas de guardado. Solo las ocupadas: el hueco no es un dato. */
	TArray<FSavedSlot> AGuardado(const UInventoryComponent* Inv)
	{
		TArray<FSavedSlot> Fuera;
		if (Inv == nullptr)
		{
			return Fuera;
		}

		const TArray<FInventorySlot>& Casillas = Inv->GetSlots();
		for (int32 i = 0; i < Casillas.Num(); ++i)
		{
			if (Casillas[i].IsEmpty() || Casillas[i].Item == nullptr)
			{
				continue;
			}

			FSavedSlot Linea;
			Linea.Index = i;
			Linea.ItemID = Casillas[i].Item->ItemID;
			Linea.Quantity = Casillas[i].Quantity;
			Fuera.Add(Linea);
		}
		return Fuera;
	}

	/** Lineas de guardado -> casillas, traduciendo ItemID con el registro. */
	TArray<FInventorySlot> ADelMundo(const TArray<FSavedSlot>& Lineas, int32 NumCasillas, UItemRegistry* Registro)
	{
		TArray<FInventorySlot> Casillas;
		Casillas.SetNum(NumCasillas);

		for (const FSavedSlot& Linea : Lineas)
		{
			if (!Casillas.IsValidIndex(Linea.Index) || Registro == nullptr)
			{
				continue;
			}

			// Un item que ya no existe en el catalogo se salta en silencio: es
			// mejor cargar la partida sin el que no poder cargarla.
			if (UItemDataAsset* Item = Registro->FindItem(Linea.ItemID))
			{
				Casillas[Linea.Index] = FInventorySlot(Item, Linea.Quantity);
			}
		}
		return Casillas;
	}
}

USaveGameSubsystem* USaveGameSubsystem::Obtener(const UObject* Contexto)
{
	const UWorld* Mundo = GEngine ? GEngine->GetWorldFromContextObject(Contexto, EGetWorldErrorMode::ReturnNull) : nullptr;
	const UGameInstance* Instancia = Mundo ? Mundo->GetGameInstance() : nullptr;
	return Instancia ? const_cast<UGameInstance*>(Instancia)->GetSubsystem<USaveGameSubsystem>() : nullptr;
}

void USaveGameSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	HandleMapaCargado = FCoreUObjectDelegates::PostLoadMapWithWorld.AddUObject(
		this, &USaveGameSubsystem::AlCargarMapa);
}

void USaveGameSubsystem::Deinitialize()
{
	FCoreUObjectDelegates::PostLoadMapWithWorld.Remove(HandleMapaCargado);
	Super::Deinitialize();
}

FName USaveGameSubsystem::NombreDeMapa(const UWorld* Mundo)
{
	if (Mundo == nullptr)
	{
		return NAME_None;
	}

	// En PIE el nombre llega como UEDPIE_0_L_TestSandbox. El segundo argumento
	// de GetCurrentLevelName es justo quitar ese prefijo: sin el, una partida
	// guardada en el editor creeria estar en otro mapa al cargarla.
	return FName(*UGameplayStatics::GetCurrentLevelName(Mundo, true));
}

bool USaveGameSubsystem::GuardarPartida(const FString& Ranura)
{
	UWorld* Mundo = GetGameInstance() ? GetGameInstance()->GetWorld() : nullptr;
	APawn* Peon = UGameplayStatics::GetPlayerPawn(Mundo, 0);
	if (Mundo == nullptr || Peon == nullptr)
	{
		return false;
	}

	USpaceMountSaveGame* Datos = Cast<USpaceMountSaveGame>(
		UGameplayStatics::CreateSaveGameObject(USpaceMountSaveGame::StaticClass()));
	if (Datos == nullptr)
	{
		return false;
	}

	Datos->GuardadoEn = FDateTime::Now();
	Datos->Mapa = NombreDeMapa(Mundo);
	Datos->Posicion = Peon->GetActorLocation();

	// La rotacion que se guarda es la del CONTROLADOR, no la del cuerpo: es la
	// que decide hacia donde mira la camara, y el cuerpo la sigue. Guardar la
	// del actor devolveria al jugador mirando a donde andaba, no a donde veia.
	if (const APlayerController* Mando = Cast<APlayerController>(Peon->GetController()))
	{
		Datos->Rotacion = Mando->GetControlRotation();
	}
	else
	{
		Datos->Rotacion = Peon->GetActorRotation();
	}

	if (const UHealthComponent* Vida = Peon->FindComponentByClass<UHealthComponent>())
	{
		Datos->Vida = Vida->GetHealth();
	}

	if (const UInventoryComponent* Inv = Peon->FindComponentByClass<UInventoryComponent>())
	{
		Datos->Mochila = AGuardado(Inv);
		Datos->RanuraEmpunada = Inv->GetSelectedHotbarSlot();
	}

	if (const UCraftingComponent* Crafteo = Peon->FindComponentByClass<UCraftingComponent>())
	{
		Datos->RecetasDesbloqueadas = Crafteo->GetUnlockedRecipes();
	}

	for (TActorIterator<AStorageContainerBase> It(Mundo); It; ++It)
	{
		FSavedContainer Cofre;
		Cofre.ActorName = It->GetFName();
		Cofre.Slots = AGuardado(It->GetInventory());
		Datos->Cofres.Add(Cofre);
	}

	for (TActorIterator<APickupActorBase> It(Mundo); It; ++It)
	{
		const UItemDataAsset* Item = It->GetItemData();
		if (Item == nullptr)
		{
			continue;
		}

		FSavedPickup Monton;
		Monton.ItemID = Item->ItemID;
		Monton.Quantity = It->GetQuantity();
		Monton.Transform = It->GetActorTransform();
		Monton.Clase = FSoftClassPath(It->GetClass());
		Datos->Suelo.Add(Monton);
	}

	if (!UGameplayStatics::SaveGameToSlot(Datos, Ranura, 0))
	{
		return false;
	}

	OnPartidaGuardada.Broadcast(Ranura);
	return true;
}

bool USaveGameSubsystem::HayPartida(const FString& Ranura) const
{
	return UGameplayStatics::DoesSaveGameExist(Ranura, 0);
}

bool USaveGameSubsystem::BorrarPartida(const FString& Ranura)
{
	return UGameplayStatics::DeleteGameInSlot(Ranura, 0);
}

USpaceMountSaveGame* USaveGameSubsystem::LeerPartida(const FString& Ranura) const
{
	return Cast<USpaceMountSaveGame>(UGameplayStatics::LoadGameFromSlot(Ranura, 0));
}

bool USaveGameSubsystem::CargarPartida(const FString& Ranura)
{
	USpaceMountSaveGame* Datos = LeerPartida(Ranura);
	UWorld* Mundo = GetGameInstance() ? GetGameInstance()->GetWorld() : nullptr;
	if (Datos == nullptr || Mundo == nullptr)
	{
		return false;
	}

	RanuraPendiente = Ranura;

	// Misma pantalla: se aplica ya. Otro mapa: se abre y se aplica cuando haya
	// arrancado, porque aplicarlo ahora escribiria sobre el mundo que se va.
	if (Datos->Mapa == NombreDeMapa(Mundo) || Datos->Mapa.IsNone())
	{
		AplicarAlMundo(Datos, Mundo);
		OnPartidaCargada.Broadcast(Ranura);
		return true;
	}

	Pendiente = Datos;
	UGameplayStatics::OpenLevel(Mundo, Datos->Mapa);
	return true;
}

void USaveGameSubsystem::AlCargarMapa(UWorld* Mundo)
{
	if (Pendiente == nullptr || Mundo == nullptr)
	{
		return;
	}

	// Un fotograma de margen: los cofres tiran su loot en BeginPlay y el peon
	// todavia se esta posesionando. Aplicar aqui mismo se lo comeria el mapa.
	Mundo->GetTimerManager().SetTimer(HandleAplicar, this,
		&USaveGameSubsystem::AplicarPendiente, 0.2f, false);
}

void USaveGameSubsystem::AplicarPendiente()
{
	UWorld* Mundo = GetGameInstance() ? GetGameInstance()->GetWorld() : nullptr;
	if (Pendiente == nullptr || Mundo == nullptr)
	{
		return;
	}

	AplicarAlMundo(Pendiente, Mundo);
	const FString Ranura = RanuraPendiente;
	Pendiente = nullptr;
	OnPartidaCargada.Broadcast(Ranura);
}

void USaveGameSubsystem::AplicarAlMundo(USpaceMountSaveGame* Datos, UWorld* Mundo)
{
	APawn* Peon = UGameplayStatics::GetPlayerPawn(Mundo, 0);
	if (Datos == nullptr || Peon == nullptr)
	{
		return;
	}

	UItemRegistry* Registro = UItemRegistry::De(Mundo);

	Peon->SetActorLocation(Datos->Posicion, false, nullptr, ETeleportType::TeleportPhysics);
	Peon->SetActorRotation(FRotator(0.0f, Datos->Rotacion.Yaw, 0.0f));
	if (APlayerController* Mando = Cast<APlayerController>(Peon->GetController()))
	{
		Mando->SetControlRotation(Datos->Rotacion);
	}

	if (UHealthComponent* Vida = Peon->FindComponentByClass<UHealthComponent>())
	{
		Vida->RestoreHealth(Datos->Vida);
	}

	if (UInventoryComponent* Inv = Peon->FindComponentByClass<UInventoryComponent>())
	{
		Inv->RestoreSlots(ADelMundo(Datos->Mochila, Inv->GetNumSlots(), Registro));
		Inv->SetSelectedHotbarSlot(Datos->RanuraEmpunada);
	}

	if (UCraftingComponent* Crafteo = Peon->FindComponentByClass<UCraftingComponent>())
	{
		Crafteo->RestoreUnlockedRecipes(Datos->RecetasDesbloqueadas);
	}

	// Los cofres se buscan por nombre de actor. Uno que ya no exista en el mapa
	// se ignora, y uno que el guardado no conozca se queda con su loot.
	for (TActorIterator<AStorageContainerBase> It(Mundo); It; ++It)
	{
		const FSavedContainer* Guardado = Datos->Cofres.FindByPredicate(
			[&It](const FSavedContainer& C) { return C.ActorName == It->GetFName(); });

		if (Guardado == nullptr)
		{
			continue;
		}

		if (UInventoryComponent* Inv = It->GetInventory())
		{
			Inv->RestoreSlots(ADelMundo(Guardado->Slots, Inv->GetNumSlots(), Registro));
		}
	}

	// El suelo se rehace entero: se tira lo que haya y se recrea la lista. Asi
	// no hace falta llevar la cuenta de que montones del mapa estaban ya
	// recogidos, que es donde se cuelan los fallos.
	TArray<AActor*> Viejos;
	for (TActorIterator<APickupActorBase> It(Mundo); It; ++It)
	{
		Viejos.Add(*It);
	}
	for (AActor* Viejo : Viejos)
	{
		Viejo->Destroy();
	}

	for (const FSavedPickup& Monton : Datos->Suelo)
	{
		UClass* Clase = Monton.Clase.TryLoadClass<APickupActorBase>();
		UItemDataAsset* Item = Registro ? Registro->FindItem(Monton.ItemID) : nullptr;
		if (Clase == nullptr || Item == nullptr)
		{
			continue;
		}

		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

		if (APickupActorBase* Nuevo = Mundo->SpawnActor<APickupActorBase>(Clase, Monton.Transform, Params))
		{
			Nuevo->InitializePickup(Item, Monton.Quantity);
		}
	}
}
