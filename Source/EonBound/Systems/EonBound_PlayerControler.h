// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "EonBound_PlayerControler.generated.h"

struct FInputActionValue;
class UInputAction;
class UInputMappingContext;
class ACameraActor;
class UEonBound_CombatManager;
class AEonBound_GameMode;
class AEonBound_Character;
class AEonBound_CombatCameraActor;

/**
 * 
 */
UCLASS()
class EONBOUND_API AEonBound_PlayerControler : public APlayerController
{
	GENERATED_BODY()
	
public:
	AEonBound_PlayerControler();
	
protected:
	virtual void BeginPlay() override;
	virtual void SetupInputComponent() override;

	UPROPERTY(EditDefaultsOnly, Category = "Input|Mapping")
	TObjectPtr<UInputMappingContext> InputMappingContext;

	UPROPERTY(Transient)
	TObjectPtr<ACameraActor> CameraActor;
	
	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputAction> BasicAttackAction;
	
	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputAction> SkillAction;
	
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> UltimateAction;
	
	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputAction> InteractAction;
	
	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputAction> CancelAction;
	
	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputAction> MoveCursor;
	
	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputAction> ValidateAction;

private:
	void HandleBasicAttack();
	void HandleSkill();
	void HandleUltimate();
	void HandleInteract();
	void HandleCancel();
	void HandleMoveCursor(const FInputActionValue& Value);
	void HandleValidate();

	UPROPERTY()
	TObjectPtr<UEonBound_CombatManager> Manager;
	
	UPROPERTY()
	TObjectPtr<AEonBound_Character> CursorTarget;
	
public:
	
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	
	AEonBound_CombatCameraActor* GetCombatCamera() const;
	
	UFUNCTION(BlueprintCallable, Category = "Camera")
	void SetCameraActor(ACameraActor* NewCameraActor);
	
	UFUNCTION(BlueprintCallable, Category = "Camera")
	ACameraActor* GetCameraActor() const;
	
	void SetManagerREF (UEonBound_CombatManager* InManager);
	
};
