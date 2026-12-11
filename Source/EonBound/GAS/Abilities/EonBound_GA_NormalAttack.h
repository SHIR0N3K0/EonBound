// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Abilities/GameplayAbility.h"
#include "EonBound_SkillTypes.h"
#include "EonBound_GA_NormalAttack.generated.h"

/**
 * 
 */
UCLASS()
class EONBOUND_API UEonBound_GA_NormalAttack : public UGameplayAbility
{
	GENERATED_BODY()

public:
	UEonBound_GA_NormalAttack();
	
protected:
	
	UPROPERTY()
	TSubclassOf<UGameplayEffect> DamageEffectClass;
	
	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle,const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo,const FGameplayEventData* TriggerEventData) override;
	
	
	
	//Delay timer handle to delay the end of the ability to allow the animation to play before ending the ability.
	FTimerHandle AnimDelayTimerHandle;
	
	void OnDelayTimerFinished();
	
	const FGameplayAbilityActorInfo* ActorInfoCopy = nullptr;
	
	UPROPERTY(EditDefaultsOnly, Category = "Energy", meta = (ClampMin = "0"))
	float EnergyGain = 20.f;
	
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Camera")
	FCombatViewPointSetup TargetingShot;
	
	UPROPERTY()
	float DelayTimer = 0.3f;
	
public:
	
	const FCombatViewPointSetup& GetTargetingShot() const { return TargetingShot; }
};
