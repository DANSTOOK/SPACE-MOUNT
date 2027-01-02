// Space Mount - Systems/Combat

#include "Systems/Combat/DamageNumberWidget.h"

#include "Components/TextBlock.h"

void UDamageNumberWidget::Pintar(int32 Cantidad, FLinearColor Color, float Escala)
{
	if (Cifra == nullptr)
	{
		return;
	}

	Cifra->SetText(FText::AsNumber(Cantidad));
	Cifra->SetColorAndOpacity(FSlateColor(Color));

	// La escala va en el render, no en la fuente: cambiar el tamano de la
	// fuente obligaria a Slate a rasterizar un glifo nuevo en el fotograma
	// del impacto, que es justo cuando no conviene.
	SetRenderScale(FVector2D(Escala, Escala));
}
