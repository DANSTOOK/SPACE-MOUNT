// Space Mount - Core

#include "Core/SpaceMountUIStatics.h"
#include "Framework/Application/SlateApplication.h"

namespace
{
	/** Umbral original, guardado en la primera llamada para poder devolverlo. */
	TOptional<float> OriginalDragTriggerDistance;
}

void USpaceMountUIStatics::SetDragTriggerDistance(float Pixels)
{
	if (!FSlateApplication::IsInitialized())
	{
		return;
	}

	FSlateApplication& Slate = FSlateApplication::Get();

	if (!OriginalDragTriggerDistance.IsSet())
	{
		OriginalDragTriggerDistance = Slate.GetDragTriggerDistance();
	}

	Slate.SetDragTriggerDistance(FMath::Max(0.0f, Pixels));
}

float USpaceMountUIStatics::GetDragTriggerDistance()
{
	return FSlateApplication::IsInitialized()
		? FSlateApplication::Get().GetDragTriggerDistance()
		: 0.0f;
}

void USpaceMountUIStatics::RestoreDragTriggerDistance()
{
	if (!FSlateApplication::IsInitialized() || !OriginalDragTriggerDistance.IsSet())
	{
		return;
	}

	FSlateApplication::Get().SetDragTriggerDistance(OriginalDragTriggerDistance.GetValue());
	OriginalDragTriggerDistance.Reset();
}
