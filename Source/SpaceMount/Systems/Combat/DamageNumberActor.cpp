// Space Mount - Systems/Combat

#include "Systems/Combat/DamageNumberActor.h"

#include "Components/WidgetComponent.h"
#include "Components/SceneComponent.h"
#include "Systems/Combat/DamageNumberWidget.h"
#include "Camera/PlayerCameraManager.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/Engine.h"
#include "Engine/World.h"

ADamageNumberActor::ADamageNumberActor()
{
	// Presentacion pura y de vida corta: sube, se desvanece y se destruye.
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = true;

	// Sin colision de ninguna clase: un numero no puede pararle un disparo a
	// nadie ni aparecer como blanco del trazo del laser.
	SetActorEnableCollision(false);

	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Raiz")));

	// Espacio de PANTALLA: el widget se dibuja proyectando la posicion del
	// actor, asi que el texto se rasteriza al tamano al que se ve. Es lo que
	// quita el borroso del texto de mundo.
	Lienzo = CreateDefaultSubobject<UWidgetComponent>(TEXT("Numero"));
	Lienzo->SetupAttachment(GetRootComponent());
	Lienzo->SetWidgetSpace(EWidgetSpace::Screen);
	Lienzo->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Lienzo->SetGenerateOverlapEvents(false);
	Lienzo->SetCastShadow(false);
}

ADamageNumberActor* ADamageNumberActor::Mostrar(const UObject* Contexto, TSubclassOf<ADamageNumberActor> Clase,
	FVector Lugar, float Cantidad, float MultiplicadorZona, bool bMortal)
{
	if (Clase == nullptr || Contexto == nullptr)
	{
		return nullptr;
	}

	UWorld* const Mundo = GEngine->GetWorldFromContextObject(Contexto, EGetWorldErrorMode::ReturnNull);
	if (Mundo == nullptr)
	{
		return nullptr;
	}

	FActorSpawnParameters Params;
	// AlwaysSpawn: nace dentro de la capsula del enemigo al que acabas de dar,
	// asi que cualquier comprobacion de solape lo cancelaria justo siempre.
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	ADamageNumberActor* const Numero = Mundo->SpawnActor<ADamageNumberActor>(Clase, Lugar, FRotator::ZeroRotator, Params);
	if (Numero != nullptr)
	{
		Numero->Configurar(Cantidad, MultiplicadorZona, bMortal);
	}

	return Numero;
}

void ADamageNumberActor::Configurar(float Cantidad, float MultiplicadorZona, bool bMortal)
{
	if (Lienzo == nullptr)
	{
		return;
	}

	Lienzo->SetDrawSize(FVector2D(TamanyoLienzo));
	if (ClaseWidget != nullptr && Lienzo->GetWidgetClass() != ClaseWidget)
	{
		Lienzo->SetWidgetClass(ClaseWidget);
	}
	Lienzo->InitWidget();

	const bool bCritico = MultiplicadorZona >= UmbralCritico;
	ColorBase = bMortal ? ColorMortal : (bCritico ? ColorCritico : ColorNormal);

	// Un critico se ve mas grande, no solo de otro color: el tamano se lee
	// antes que el tono, sobre todo con el terreno lunar claro de fondo.
	const float Escala = (bMortal || bCritico) ? 1.35f : 1.0f;

	// Sin decimales: "62" se lee de un vistazo, "62.5" no. El dano por zona da
	// medios a proposito, y redondear es lo que hace cualquier juego.
	if (UDamageNumberWidget* const W = Cast<UDamageNumberWidget>(Lienzo->GetUserWidgetObject()))
	{
		W->Pintar(FMath::RoundToInt(Cantidad), ColorBase, Escala);
	}

	// La deriva solo a los lados y hacia arriba: hacia la camara cambiaria el
	// tamano aparente y parecerian numeros distintos.
	AddActorWorldOffset(FVector(
		FMath::FRandRange(-Deriva, Deriva),
		FMath::FRandRange(-Deriva, Deriva),
		FMath::FRandRange(0.0f, Deriva * 0.5f)));
}

void ADamageNumberActor::BeginPlay()
{
	Super::BeginPlay();

	SetLifeSpan(Duracion + 0.1f);
}

bool ADamageNumberActor::DelanteDeLaCamara() const
{
	const UWorld* const Mundo = GetWorld();
	if (Mundo == nullptr)
	{
		return false;
	}

	const APlayerController* const Mando = UGameplayStatics::GetPlayerController(Mundo, 0);
	if (Mando == nullptr || Mando->PlayerCameraManager == nullptr)
	{
		return false;
	}

	const FVector Ojo = Mando->PlayerCameraManager->GetCameraLocation();
	const FVector Mirada = Mando->PlayerCameraManager->GetCameraRotation().Vector();
	return FVector::DotProduct(Mirada, (GetActorLocation() - Ojo).GetSafeNormal()) > 0.0f;
}

void ADamageNumberActor::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	Vivido += DeltaTime;

	AddActorWorldOffset(FVector(0.0f, 0.0f, Subida * DeltaTime));

	if (Lienzo == nullptr || Duracion <= 0.0f)
	{
		return;
	}

	// Un widget de pantalla detras de la camara proyecta a cualquier sitio:
	// es el mismo fallo que ponia la chapa del enemigo junto al casco del
	// jugador. Se apaga mirando el producto escalar.
	Lienzo->SetVisibility(DelanteDeLaCamara());

	const float Avance = FMath::Clamp(Vivido / Duracion, 0.0f, 1.0f);
	const float Inicio = 1.0f - FMath::Clamp(FraccionDesvanecido, 0.0f, 1.0f);

	if (Avance > Inicio)
	{
		const float Resto = FMath::Clamp((Avance - Inicio) / FMath::Max(KINDA_SMALL_NUMBER, 1.0f - Inicio), 0.0f, 1.0f);
		if (UUserWidget* const W = Lienzo->GetUserWidgetObject())
		{
			W->SetRenderOpacity(1.0f - Resto);
		}
	}

	if (Avance >= 1.0f)
	{
		Destroy();
	}
}
