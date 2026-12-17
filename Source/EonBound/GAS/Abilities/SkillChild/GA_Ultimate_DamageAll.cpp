// Fill out your copyright notice in the Description page of Project Settings.


#include "EonBound/GAS/Abilities/SkillChild/GA_Ultimate_DamageAll.h"

#include "AbilitySystemComponent.h"
#include "EonBound/Character/EonBound_Character.h"
#include "EonBound/GAS/Effects/Combat/EonBound_GE_Attack.h"

UGA_Ultimate_DamageAll::UGA_Ultimate_DamageAll()
{
	// Ciblage : tous les ennemis.
	Targeting.Team = ESkillTargetTeam::Enemy;
	Targeting.Pattern = ESkillTargetPattern::All;
	
	DamageEffectClass = UEonBound_GE_Attack::StaticClass();
	DamageMultiplier = 2.f;
}

void UGA_Ultimate_DamageAll::ActivateAbility(const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo,
	const FGameplayEventData* TriggerEventData)
{
	Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);

	if (!ActorInfo || !ActorInfo->AbilitySystemComponent.IsValid())
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	AEonBound_Character* Caster = Cast<AEonBound_Character>(ActorInfo->AvatarActor.Get());

	if (!Caster || Caster->GetCurrentActionTargets().IsEmpty() || !DamageEffectClass)
	{
		UE_LOG(LogTemp, Error, TEXT("[Ultimate] Caster, cibles ou DamageEffectClass manquants."));
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	// CommitSkill termine déjà l'ability en cas d'échec.
	if (!CommitSkill(Handle, ActorInfo, ActivationInfo))
	{
		return;
	}

	// Paiement du coût en énergie.
	if (!SpendEnergy(ActorInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}
	
	// Copie des cibles : la liste du personnage sera vidée à la fin de l'action.
	for (AEonBound_Character* Target : TArray<TObjectPtr<AEonBound_Character>>(Caster->GetCurrentActionTargets()))
	{
		ApplyHit(ActorInfo, Target);
	}

	ApplySkillCooldown(ActorInfo);
	FinishSkillAction(DelayBeforeFinish);
}