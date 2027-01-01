// Space Mount - Systems/Combat

#include "Systems/Combat/DamageNumberActor.h"

#include "Components/TextRenderComponent.h"
#include "Engine/Font.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"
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

	Texto = CreateDefaultSubobject<UTextRenderComponent>(TEXT("Numero"));
	SetRootComponent(Texto);
	Texto->SetHorizontalAlignment(EHTA_Center);
	Texto->SetVerticalAlignment(EVRTA_TextCenter);
	Texto->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Texto->SetGenerateOverlapEvents(false);
	Texto->SetCastShadow(false);

	// El material de texto POR DEFECTO es enmascarado e ignora el alfa, asi que
	// con el el numero no podria desvanecerse: desapareceria de golpe. El
	// translucido del motor si lo respeta.
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> MatTexto(
		TEXT("/Engine/EngineMaterials/DefaultTextMaterialTranslucent.DefaultTextMaterialTranslucent"));
	if (MatTexto.Succeeded())
	{
		Texto->SetTextMaterial(MatTexto.Object);
	}

	static ConstructorHelpers::FObjectFinder<UFont> Fuente(
		TEXT("/Engine/EngineFonts/RobotoDistanceField.RobotoDistanceField"));
	if (Fuente.Succeeded())
	{
		Texto->SetFont(Fuente.Object);
	}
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
	if (Texto == nullptr)
	{
		return;
	}

	// Sin decimales: "62" se lee de un vistazo, "62.5" no. El dano por zona da
	// medios a proposito, y redondear es lo que hace cualquier juego.
	Texto->SetText(FText::AsNumber(FMath::RoundToInt(Cantidad)));

	const bool bCritico = MultiplicadorZona >= UmbralCritico;
	ColorBase = bMortal ? ColorMortal : (bCritico ? ColorCritico : ColorNormal);
	Texto->SetTextRenderColor(ColorBase.ToFColor(/*bSRGB=*/true));

	// Un critico se ve mas grande, no solo de otro color: el tamano se lee
	// antes que el tono, sobre todo con el terreno lunar claro de fondo.
	const float Escala = (bMortal || bCritico) ? 1.35f : 1.0f;
	Texto->SetWorldSize(Tamanyo * Escala);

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
	MirarCamara();
}

void ADamageNumberActor::MirarCamara()
{
	const UWorld* const Mundo = GetWorld();
	if (Mundo == nullptr)
	{
		return;
	}

	const APlayerController* const Mando = UGameplayStatics::GetPlayerController(Mundo, 0);
	if (Mando == nullptr || Mando->PlayerCameraManager == nullptr)
	{
		return;
	}

	const FVector Ojo = Mando->PlayerCameraManager->GetCameraLocation();

	FRotator Giro = (Ojo - GetActorLocation()).Rotation();
	if (bMediaVuelta)
	{
		// Media vuelta y pitch invertido: al girar 180 grados el frente se da
		// la vuelta, asi que el cabeceo tiene que cambiar de signo o el texto
		// se inclina al reves que la camara.
		Giro.Yaw += 180.0f;
		Giro.Pitch *= -1.0f;
	}
	Giro.Roll = 0.0f;

	SetActorRotation(Giro);
}

void ADamageNumberActor::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	Vivido += DeltaTime;

	AddActorWorldOffset(FVector(0.0f, 0.0f, Subida * DeltaTime));
	MirarCamara();

	if (Texto == nullptr || Duracion <= 0.0f)
	{
		return;
	}

	const float Avance = FMath::Clamp(Vivido / Duracion, 0.0f, 1.0f);
	const float Inicio = 1.0f - FMath::Clamp(FraccionDesvanecido, 0.0f, 1.0f);

	if (Avance > Inicio)
	{
		const float Resto = FMath::Clamp((Avance - Inicio) / FMath::Max(KINDA_SMALL_NUMBER, 1.0f - Inicio), 0.0f, 1.0f);
		FLinearColor Color = ColorBase;
		Color.A = 1.0f - Resto;
		Texto->SetTextRenderColor(Color.ToFColor(/*bSRGB=*/true));
	}

	if (Avance >= 1.0f)
	{
		Destroy();
	}
}
