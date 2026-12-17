// Fill out your copyright notice in the Description page of Project Settings.


#include "EonBound_GA_NormalAttack.h"
#include "AbilitySystemBlueprintLibrary.h"
#include "EonBound/GAS/Effects/Combat/EonBound_GE_Attack.h"
#include "AbilitySystemComponent.h"
#include "GameplayTagContainer.h"
#include "EonBound/Character/EonBound_Character.h"

UEonBound_GA_NormalAttack::UEonBound_GA_NormalAttack()
{
	DamageEffectClass = UEonBound_GE_Attack::StaticClass();
	//New API: Set the ability's asset tags to "Ability.BasicAttack" for identification and filtering purposes.
	FGameplayTag BasicAttackTag = FGameplayTag::RequestGameplayTag(FName("Ability.BasicAttack"));
	SetAssetTags(FGameplayTagContainer(BasicAttackTag));
	EnergyGain = 20.f;

}

void UEonBound_GA_NormalAttack::ActivateAbility(const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo,
	const FGameplayEventData* TriggerEventData)
{
	Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);
	
	// Récupère l'attaquant, sa cible actuelle et l'effet de dégâts à appliquer.
	AEonBound_Character* Attacker = Cast<AEonBound_Character>(ActorInfo->AvatarActor.Get());

	if (!Attacker || Attacker->GetCurrentActionTargets().IsEmpty() ||!DamageEffectClass)
	{
		EndAbility(Handle, ActorInfo, ActivationInfo,true, true);
		return;
	}
	
	if (!CommitSkill(Handle, ActorInfo, ActivationInfo))
	{
		return;
	}
	
	for (AEonBound_Character* Target : TArray<TObjectPtr<AEonBound_Character>>(Attacker->GetCurrentActionTargets()))
	{
		ApplyHit(ActorInfo, Target);
	}
	
	FinishSkillAction(DelayBeforeFinish);
	
}
