// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "CombatHUD_UserWidget.generated.h"

class UOverlay;
class UEonBound_CombatManager;
class UButton;
class UTextBlock;
class UHorizontalBox;
class UVerticalBox;
class UPlayerStatut_UserWidget;
class AEonBound_Character;
/**
 * 
 */

enum class ECombatHUDState : uint8
{
	Basic,
	Skill,
	Ult
};

UCLASS()
class EONBOUND_API UCombatHUD_UserWidget : public UUserWidget
{
	GENERATED_BODY()
	
protected:
	
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UHorizontalBox> HB_PlayerStatus;
	
	UPROPERTY(EditDefaultsOnly, Category = "Combat HUD")
	TSubclassOf<UPlayerStatut_UserWidget> PlayerStatusWidgetClass;
	
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> BTN_Basic;
	
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UOverlay> Overlay_Basic;
	
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> BTN_Skill;
	
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UOverlay> Overlay_Skill;
	
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> TXT_CoolDownSkill;
	
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UOverlay> Overlay_Ult;
	
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UButton> BTN_Ult;
	
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> TXT_EnergyValue;
	
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UVerticalBox> VB_TurnOrder;
	
	virtual void NativeConstruct() override;
	
public:
	
	
	void InitializePlayerStatuses(const TArray<AEonBound_Character*>& PlayerCharacters);
	
	//void InitializePlayerTurnOrder();
	
	UFUNCTION()
	void AddPlayerStatusWidget(UUserWidget* PlayerStatusWidget);
	
	UFUNCTION()
	void OnBasicButtonClicked();
	
	UFUNCTION()
	void OnSkillButtonClicked();
	
	UFUNCTION()
	void OnUltButtonClicked();
	
	UPROPERTY()
	TObjectPtr<UEonBound_CombatManager> CombatManagerRef;
	
	void SetButtonVisibility(ECombatHUDState State, bool bIsVisible);
	
	void SetSkillButtonEnabled(bool bEnabled);
	
	void SetUltButtonEnabled(bool bEnabled);
	
	void SetSkillCooldown(int32 RemainingTurns);
	
	void SetEnergyDisplay(float Current, float Max);

	// Pour le futur matériau de remplissage : Percent va de 0 à 1.
	UFUNCTION()
	void OnEnergyUpdated(float Current, float Max, float Percent);
	
	// Affiche l'ordre prévisionnel des prochains tours. Si bFirstIsActing, le premier agit déjà.
	void UpdateTurnOrder(const TArray<AEonBound_Character*>& Order, bool bFirstIsActing);
};
