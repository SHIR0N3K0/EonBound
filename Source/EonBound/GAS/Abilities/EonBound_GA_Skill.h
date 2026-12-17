// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Abilities/GameplayAbility.h"
#include "EonBound_SkillTypes.h"

#include "EonBound_GA_Skill.generated.h"


class AEonBound_Character;
/**
 * 
 */
UCLASS(Abstract)
class EONBOUND_API UEonBound_GA_Skill : public UGameplayAbility
{
	GENERATED_BODY()
	
public:
	UEonBound_GA_Skill();
	
	virtual bool CanActivateAbility(const FGameplayAbilitySpecHandle Handle,
		const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayTagContainer* SourceTags = nullptr,
		const FGameplayTagContainer* TargetTags = nullptr,
		FGameplayTagContainer* OptionalRelevantTags = nullptr) const override;
	
	const FSkillTargeting& GetTargeting() const { return Targeting; }
	const FGameplayTag& GetCooldownTag() const { return CooldownTag; }
	
	const FCombatViewPointSetup& GetTargetingShot() const { return TargetingShot; }
	
protected:

	UPROPERTY(EditDefaultsOnly, Category = "Targeting")
	FSkillTargeting Targeting;
	
	// Cooldown
	UPROPERTY(EditDefaultsOnly, Category = "Cooldown")
	TSubclassOf<UGameplayEffect> CooldownEffect;

	UPROPERTY(EditDefaultsOnly, Category = "Cooldown", meta = (ClampMin = "0"))
	int32 CooldownTurns = 0;

	UPROPERTY(EditDefaultsOnly, Category = "Cooldown")
	FGameplayTag CooldownTag;
	
	UPROPERTY(EditDefaultsOnly, Category = "Damage")
	TSubclassOf<UGameplayEffect> DamageEffectClass;
	
	// Dégâts = Attaque × ce multiplicateur (avant critique).
	UPROPERTY(EditDefaultsOnly, Category = "Damage", meta = (ClampMin = "0"))
	float DamageMultiplier = 1.f;
	
	// Activation
	bool CommitSkill(const FGameplayAbilitySpecHandle Handle,const FGameplayAbilityActorInfo* ActorInfo,const FGameplayAbilityActivationInfo ActivationInfo);

	// Cooldown
	void ApplySkillCooldown(const FGameplayAbilityActorInfo* ActorInfo);
	
	// Fin d'action commune : attend Delay secondes, prévient le CombatManager, puis termine l'ability.
	void FinishSkillAction(float Delay = 0.3f);
	
	bool ApplyHit(const FGameplayAbilityActorInfo* ActorInfo, AEonBound_Character* Target);
	
	// Énergie gagnée par le lanceur à la fin de la compétence.
	UPROPERTY(EditDefaultsOnly, Category = "Energy", meta = (ClampMin = "0"))
	float EnergyGain = 30.f;
	
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Camera")
	FCombatViewPointSetup TargetingShot;
	
	// Temps d'attente avant de prévenir le CombatManager que l'action est terminée (permet à l'animation de se terminer).
	UPROPERTY(EditDefaultsOnly, Category = "Timing", meta = (ClampMin = "0"))
	float DelayBeforeFinish = 0.3f;

private:
	void OnFinishSkillActionTimer();

	FTimerHandle FinishActionTimerHandle;
};
