// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "EonBound_CombatCameraActor.h"
#include "EonBound_CombatState.h"
#include "UObject/Object.h"
#include "EonBound/GAS/Abilities/EonBound_SkillTypes.h"
#include "EonBound_CombatManager.generated.h"

class AEonBound_Character;
class UCombatHUD_UserWidget;
class APlayerController;

UENUM()
enum class ECombatCommand : uint8
{
	None,
	Basic,
	Skill,
	Ultimate
};

/**
 * 
 */
UCLASS()
class EONBOUND_API UEonBound_CombatManager : public UObject
{
	GENERATED_BODY()
	
public:
	UEonBound_CombatManager();

	UFUNCTION(BlueprintCallable, Category = "Combat")
	void StartCombat();

	UFUNCTION(BlueprintCallable, Category = "Combat")
	void NotifyActionFinished();

	UFUNCTION(BlueprintCallable, Category = "Combat")
	void CheckCombatEnd();

	//UFUNCTION(BlueprintPure, Category = "Combat")
	//EEonBound_CombatState GetCombatState() const;
	
	UPROPERTY(EditDefaultsOnly, Category = "Combat|UI")
	TSubclassOf<UCombatHUD_UserWidget> CombatHUDClass;

	UPROPERTY(Transient)
	TObjectPtr<UCombatHUD_UserWidget> CombatHUD;
	
protected:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Combat")
	EEonBound_CombatState CombatState = EEonBound_CombatState::Preparing;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Combat")
	TObjectPtr<AEonBound_Character> ActiveCombatant = nullptr;
	
	void ClearCombatTimers();
	
	// Jauge d'action : gain par seconde = Speed × GaugeFillRate.
	float GaugeFillRate = 0.4f;
	FTimerHandle GaugeTimerHandle;
	double LastGaugeTime = 0.0;

	void StartGaugeCharging();
	void TickGauges();
	
	// Nombre de prochains tours affichés dans le panneau d'ordre.
	static constexpr int32 TurnPreviewCount = 6;
	// Simule les prochains tours à partir des jauges actuelles.
	TArray<AEonBound_Character*> PredictTurnOrder(int32 Count) const;
	void RefreshTurnOrderPreview();
	
	void ResumeGaugeCharging();
	void FinishTurn();
	
	struct FSimulatedGauge
	{
		AEonBound_Character* Character = nullptr;
		float Gauge = 0.f;
		float Rate = 0.f; // Jauge gagnée par seconde
	};

	TArray<FSimulatedGauge> GetGauges() const;
	float GetTimeToReady(const FSimulatedGauge& Entry) const;
	int32 FindNextToPlay(const TArray<FSimulatedGauge>& Gauges) const;
	
public:
	UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Combat")
	TArray<TObjectPtr<AEonBound_Character>> PlayerCombatants;

	UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Combat")
	TArray<TObjectPtr<AEonBound_Character>> EnemyCombatants;
	
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Combat")
	TObjectPtr<AEonBound_Character> SelectedTarget = nullptr;
	
	void SetSelectedTarget(AEonBound_Character* RequestedTarget);

	void CancelTargeting();
	
	UPROPERTY()
	int32 CurrentWaveIndex = 0;

	UPROPERTY()
	int32 TotalWaves = 1;
	
	void ToggleBasicTargeting();
	void ToggleSkillTargeting();
	void ToggleUltimateTargeting();
	
	bool IsTargeting() const
	{
		return ActiveCommand == ECombatCommand::Basic || ActiveCommand == ECombatCommand::Skill 
			|| ActiveCommand == ECombatCommand::Ultimate;
	}

	void AddEnemy(AEonBound_Character* Enemy);

	void CycleTarget(int32 Direction);
	
private:
	
	void SetCombatState(EEonBound_CombatState NewState);
	void StartEnemyTurn();
	bool IsCombatantAlive(AEonBound_Character* Combatant) const;
	float GetCombatantSpeed(const AEonBound_Character* Combatant) const;
	void StartCurrentTurn(AEonBound_Character* Combatant);
	bool ValidateCombatants();
	
	// Ciblage des compétences
	void ToggleSlotTargeting(ECombatCommand Slot);
	void BeginSkillTargeting(ECombatCommand Slot);
	void ConfirmSkill();
	void EndSkillTargeting();
	void PickSkillTarget(AEonBound_Character* Clicked);
	void RefreshSkillPreview();
	void EnterIdle();
	void BlendCameraToBase();
	TArray<AEonBound_Character*> ComputeSkillTargets() const;
	
	UPROPERTY()
	TObjectPtr<AEonBound_Character> CursorTarget = nullptr;
	void SetCursorTarget(AEonBound_Character* NewCursor);
	
	void MoveTargetFocus(AEonBound_Character* FocusedTarget);
	
	void GetSelectableTargets(TArray<AEonBound_Character*>& OutTargets) const;
	AEonBound_Character* GetFocusedTarget() const;
	const FCombatViewPointSetup* GetActiveShot() const;
	ECombatCommand ActiveCommand = ECombatCommand::None;

	FSkillTargeting ActiveSkillTargeting;

	// Cibles cliquées par le joueur.
	UPROPERTY()
	TArray<TObjectPtr<AEonBound_Character>> SkillPickedTargets;

	// Cibles réellement touchées (clic + voisins, ou toute l'équipe).
	UPROPERTY()
	TArray<TObjectPtr<AEonBound_Character>> SkillPreviewTargets;
	
	AEonBound_Character* GetDefaultSkillTarget() const;
	
	FVector GetViewPointLocation(ECombatViewPoint Point) const;
	FRotator GetFormationRotation() const;
	FCameraPoses BuildShotPose(const FCombatViewPointSetup& Setup, const AEonBound_Character* Focus) const;
	
	AEonBound_CombatCameraActor* GetCombatCamera() const;
	void RefreshTargetingCamera();
	
	void ApplyShot(const FCombatViewPointSetup* Shot);
	
};
