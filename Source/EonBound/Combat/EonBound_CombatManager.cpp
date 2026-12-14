// Fill out your copyright notice in the Description page of Project Settings.


#include "EonBound_CombatManager.h"

#include "Engine/Engine.h"
#include "AbilitySystemInterface.h"
#include "AbilitySystemComponent.h"
#include "EonBound/Character/EonBound_Character.h"
#include "EonBound/GAS/EonBound_AttributeSet.h"
#include "EonBound/Systems/EonBound_PlayerControler.h"
#include "EonBound/UI/CombatHUD_UserWidget.h"
#include "GameFramework/PlayerController.h"
#include "EonBound/Combat/EonBound_CombatCameraActor.h"


UEonBound_CombatManager::UEonBound_CombatManager()
{
}

void UEonBound_CombatManager::StartCombat()
{	
	UE_LOG(LogTemp, Error, TEXT("Combat started with %d player combatants and %d enemy combatants."), PlayerCombatants.Num(), EnemyCombatants.Num());
	
	// Réinitialise le combat afin de pouvoir démarrer depuis un état connu.
	ClearCombatTimers();

	SetCombatState(EEonBound_CombatState::Preparing);

	ActiveCombatant = nullptr;
	SelectedTarget = nullptr;
	
	EndSkillTargeting();

	// Un combat ne peut pas commencer si l'une des deux équipes est vide.
	if (!ValidateCombatants())
	{
		UE_LOG(LogTemp, Error, TEXT("[Combat] Invalid combatants."));
		return;
	}

	// Vérifie immédiatement si le combat est déjà terminé
	// avant de sélectionner le premier combattant.
	CheckCombatEnd();

	if (CombatState == EEonBound_CombatState::Victory || CombatState == EEonBound_CombatState::Defeat)
	{
		return;
	}

	// Le manager est créé en C++ : chaque personnage reçoit donc sa référence
	// ici, au moment où le combat commence
	for (AEonBound_Character* Combatant : PlayerCombatants)
	{
		if (AEonBound_Character* Character = Cast<AEonBound_Character>(Combatant))
		{
			Character->SetCombatManager(this);
		}
	}

	for (AEonBound_Character* Combatant : EnemyCombatants)
	{
		if (AEonBound_Character* Character = Cast<AEonBound_Character>(Combatant))
		{
			Character->SetCombatManager(this);
		}
	}
	
	// Création du HUD de combat
	if (!IsValid(CombatHUD))
	{
		if (!CombatHUDClass)
		{
			UE_LOG(LogTemp, Error, TEXT("CombatHUDClass is not assigned in game mode."));
			return;
		}

		UWorld* World = GetWorld();

		if (!IsValid(World))
		{
			UE_LOG(LogTemp, Error, TEXT("CombatManager has no valid World."));
			return;
		}

		APlayerController* PlayerController = World->GetFirstPlayerController();

		if (!IsValid(PlayerController))
		{
			UE_LOG(LogTemp, Error, TEXT("No valid PlayerController."));
			return;
		}

		CombatHUD = CreateWidget<UCombatHUD_UserWidget>(PlayerController,CombatHUDClass);

		if (!IsValid(CombatHUD))
		{
			UE_LOG(LogTemp, Error, TEXT("Failed to create CombatHUD."));
			return;
		}

		CombatHUD->AddToViewport();
	}

	// Création et initialisation d'un statut par personnage allié
	CombatHUD->InitializePlayerStatuses(PlayerCombatants);
	CombatHUD->CombatManagerRef = this;
	
	// Les boutons restent cachés tant que personne n'a la main.
	CombatHUD->SetButtonVisibility(ECombatHUDState::Basic, false);
	CombatHUD->SetButtonVisibility(ECombatHUDState::Skill, false);
	CombatHUD->SetButtonVisibility(ECombatHUDState::Ult, false);

	SetCombatState(EEonBound_CombatState::WaitingForTurn);
	StartGaugeCharging();
	RefreshTurnOrderPreview();
}

void UEonBound_CombatManager::RequestPlayerBasicAttack(AEonBound_Character* AttackTarget)
{
	UE_LOG(LogTemp, Warning,
		TEXT("[Combat] RequestPlayerBasicAttack called. State: %s | Active: %s | Target: %s | Enemies: %d"),
			*UEnum::GetValueAsString(CombatState),*GetNameSafe(ActiveCombatant),*GetNameSafe(AttackTarget),
				EnemyCombatants.Num());
	
	if (!PlayerCombatants.Contains(ActiveCombatant))
	{
		return;
	}
	
	// Vérifie que le combat est en cours et que c'est bien le tour du joueur.
	if (CombatState != EEonBound_CombatState::PlayerTurn)
	{
		UE_LOG(LogTemp, Error,
			TEXT("[Combat] Attack blocked: expected PlayerTurn, current state is %s."),
			*UEnum::GetValueAsString(CombatState));
		return;
	}
	
	// Vérifie que le combattant actif et la cible sont valides et vivants.
	if (!IsValid(ActiveCombatant))
	{
		UE_LOG(LogTemp, Error, TEXT("[Combat] Attack blocked: ActiveCombatant is invalid."));
		return;
	}

	if (!IsValid(AttackTarget))
	{
		UE_LOG(LogTemp, Error, TEXT("[Combat] Attack blocked: Target is invalid."));
		return;
	}

	if (!IsCombatantAlive(AttackTarget))
	{
		UE_LOG(LogTemp, Error, TEXT("[Combat] Attack blocked: Target is dead or has no valid GAS health."));
		return;
	}
	
	// Vérifie que la cible est bien un ennemi.
	if (!EnemyCombatants.Contains(AttackTarget))
	{
		UE_LOG(LogTemp, Error, TEXT("[Combat] Attack blocked: Target is not in EnemyCombatants."));
		return;
	}

	// La cible est transmise au personnage attaquant.
	AEonBound_Character* Attacker = Cast<AEonBound_Character>(ActiveCombatant);
	
	if (!Attacker)
	{
		UE_LOG(LogTemp, Error,
			TEXT("[Combat] Attack blocked: ActiveCombatant is not an AEonBound_Character."));
		SetCombatState(EEonBound_CombatState::PlayerTurn);
		return;
	}

	SetCombatState(EEonBound_CombatState::ExecutingAction);
	
	Attacker->SetCurrentActionTarget(AttackTarget);
	
	if (!Attacker->TryBasicAttack())
	{
		UE_LOG(LogTemp,Error,TEXT("[Combat] Basic attack activation failed. Returning to PlayerTurn."));
		Attacker->SetCurrentActionTarget(nullptr);
		SetCombatState(EEonBound_CombatState::PlayerTurn);
		return;
	}
	
	// Le perso qui vient d'agir repart de zéro, puis la charge reprend.
	if (IsValid(ActiveCombatant))
	{
		ActiveCombatant->SetActionGauge(0.f);
	}
	
	AttackTarget->SetTargetIndicationVisibility(false);
	ActiveCommand = ECombatCommand::None;
	SelectedTarget = nullptr;
	
	FString AttackerName = Attacker->GetName();
	UE_LOG(LogTemp, Error, TEXT("The attacker is %s"), *AttackerName);
	
	if (CombatHUD)
	{
		CombatHUD->SetButtonVisibility(ECombatHUDState::Basic,false);
		CombatHUD->SetButtonVisibility(ECombatHUDState::Skill,false);
		CombatHUD->SetButtonVisibility(ECombatHUDState::Ult, false);
	}
	
	RefreshTurnOrderPreview();
	
}

void UEonBound_CombatManager::NotifyActionFinished()
{
	// Vérifie que le combat est en cours et qu'une action était en train de s'exécuter.
	if (CombatState != EEonBound_CombatState::ExecutingAction)
	{
		return;
	}

	// Les cibles de la compétence ne servent plus.
	if (IsValid(ActiveCombatant))
	{
		ActiveCombatant->SetCurrentActionTargets(TArray<AEonBound_Character*>());
	}
	
	CheckCombatEnd();
	
	// Si le combat est terminé, on ne passe pas au tour suivant.
	if (CombatState == EEonBound_CombatState::Victory || CombatState == EEonBound_CombatState::Defeat)
	{
		return;
	}
	
	// Passe au tour suivant.
	FinishTurn();
}

void UEonBound_CombatManager::CheckCombatEnd()
{
	bool bAnyPlayerAlive = false;
	bool bAnyEnemyAlive = false;

	if (CombatState == EEonBound_CombatState::Victory || CombatState == EEonBound_CombatState::Defeat)
	{
		return;
	}
	
	// Vérifie si au moins un combattant de chaque équipe est encore vivant.
	for (AEonBound_Character* Player : PlayerCombatants)
	{
		if (IsCombatantAlive(Player))
		{
			bAnyPlayerAlive = true;
			break;
		}
	}

	for (AEonBound_Character* Enemy : EnemyCombatants)
	{
		if (IsCombatantAlive(Enemy))
		{
			bAnyEnemyAlive = true;
			break;
		}
		
	}

	// Si l'une des équipes est entièrement éliminée, le combat se termine.
	if (!bAnyEnemyAlive)
	{
		if (bAnyPlayerAlive && CurrentWaveIndex + 1 < TotalWaves)
		{
			CurrentWaveIndex++;
			
			for (AEonBound_Character* Enemy : EnemyCombatants)
			{
				if (IsValid(Enemy))
				{
					Enemy->Destroy();
				}
			}
			
			EnemyCombatants.Reset();  // on retire les morts de la vague précédente
			//SpawnNextWave();          // à créer : spawn + AddEnemy pour chaque ennemi
			return;
		}
		
		ClearCombatTimers();
		
		SetCombatState(EEonBound_CombatState::Victory);
		ActiveCombatant = nullptr;

		UE_LOG(LogTemp, Warning, TEXT("VICTORY"));
		return;
	}

	if (!bAnyPlayerAlive)
	{
		ClearCombatTimers();
		
		SetCombatState(EEonBound_CombatState::Defeat);
		ActiveCombatant = nullptr;

		UE_LOG(LogTemp, Warning, TEXT("DEFEAT"));
		return;
	}
}

//EEonBound_CombatState UEonBound_CombatManager::GetCombatState() const
//{
//	return CombatState;
//}

void UEonBound_CombatManager::SetSelectedTarget(AEonBound_Character* RequestedTarget)
{
	if (CombatState != EEonBound_CombatState::PlayerTurn)
	{
		return;
	}
	
	if (ActiveCommand == ECombatCommand::None)
	{
		return;
	}
	
	// Pendant le ciblage d'une compétence, un clic choisit une cible de compétence.
	if (IsSkillTargeting())
	{
		PickSkillTarget(RequestedTarget);
		return;
	}
	
	// Si la cible demandée est invalide, morte ou n'est pas un ennemi,
	// conserver la sélection actuelle si elle est encore valide.
	if (!IsValid(RequestedTarget) || !EnemyCombatants.Contains(RequestedTarget) || !IsCombatantAlive(RequestedTarget))
	{
		if (IsValid(SelectedTarget) && EnemyCombatants.Contains(SelectedTarget) && IsCombatantAlive(SelectedTarget))
		{
			return;
		}

		// La sélection actuelle n'est plus valide : trouver un remplaçant.
		SelectFirstLivingEnemy();
		RefreshTargetingCamera();
		return;
	}
		
		// Ne rien faire si la cible est déjà sélectionnée.
	if (SelectedTarget == RequestedTarget)
	{
		return;
	}
		
		// Met à jour la visibilité de l'indication de ciblage pour l'ancienne cible.
	if (IsValid(SelectedTarget))
	{
		SelectedTarget->SetTargetIndicationVisibility(false);
	}

		// Met à jour la cible actuelle.
	SelectedTarget = RequestedTarget;
	SelectedTarget->SetTargetIndicationVisibility(true);
	
	RefreshTargetingCamera();
}

void UEonBound_CombatManager::CancelTargeting()
{
	if (CombatState != EEonBound_CombatState::PlayerTurn)
	{
		return;
	}
	
	if (ActiveCommand == ECombatCommand::None)
	{
		return;
	}
	
	EnterIdle();	
}

void UEonBound_CombatManager::ToggleBasicTargeting()
{
	if (CombatState != EEonBound_CombatState::PlayerTurn || !IsValid(ActiveCombatant))
	{
		return;
	}
	
	if (ActiveCommand == ECombatCommand::Basic)
	{
		RequestPlayerBasicAttack(SelectedTarget);
		return;
	}
	
	if (IsSkillTargeting())
	{
		EndSkillTargeting();
	}
		
	ActiveCommand = ECombatCommand::Basic;
		
	if (IsValid(SelectedTarget) && IsCombatantAlive(SelectedTarget))
	{
		SelectedTarget->SetTargetIndicationVisibility(true);
	}
	else
	{
		SelectFirstLivingEnemy();
	}
	
	RefreshTargetingCamera();
}

void UEonBound_CombatManager::ToggleSkillTargeting()
{
	ToggleSlotTargeting(ECombatCommand::Skill);
}

void UEonBound_CombatManager::ToggleUltimateTargeting()
{
	ToggleSlotTargeting(ECombatCommand::Ultimate);
}

void UEonBound_CombatManager::ToggleSlotTargeting(ECombatCommand Slot)
{
	if (CombatState != EEonBound_CombatState::PlayerTurn || !IsValid(ActiveCombatant))
	{
		return;
	}

	if (IsSkillTargeting())
	{
		// Même touche : confirmer. Autre touche : changer d'emplacement.
		if (ActiveCommand == Slot)
		{
			ConfirmSkill();
			return;
		}

		EndSkillTargeting();
	}

	BeginSkillTargeting(Slot);
}

void UEonBound_CombatManager::SetCombatState(EEonBound_CombatState NewState)
{
	// Centralise la mise à jour de l'état pour conserver des logs cohérents.
	CombatState = NewState;
	
	UE_LOG(LogTemp, Warning,TEXT("Combat state: %s"),*UEnum::GetValueAsString(CombatState));
}

void UEonBound_CombatManager::StartEnemyTurn()
{
	// Vérifie que c'est bien le tour de l'ennemi et qu'un combattant actif est défini.
	if (CombatState != EEonBound_CombatState::EnemyTurn || !IsValid(ActiveCombatant))
	{
		return;
	}
	
	AEonBound_Character* Target = nullptr;

	// Sélectionne le premier joueur encore vivant comme cible de l'attaque.
	for (AEonBound_Character* Player : PlayerCombatants)
	{
		if (IsCombatantAlive(Player))
		{
			Target = Player;
			break;
		}
	}

	if (!Target)
	{
		CheckCombatEnd();
		return;
	}

	
	AEonBound_Character* Attacker = Cast<AEonBound_Character>(ActiveCombatant);

	if (!Attacker)
	{
		UE_LOG(LogTemp, Error,
			TEXT("Le combattant ennemi n'est pas un Character compatible."));
		return;
	}

	Attacker->SetCurrentActionTarget(Target);
	SetCombatState(EEonBound_CombatState::ExecutingAction);
	
	if (!Attacker->TryBasicAttack())
	{
		Attacker->SetCurrentActionTarget(nullptr);
		UE_LOG(LogTemp,Error,TEXT("[Combat] Basic attack activation failed. Returning to EnemyTurn."));

		FinishTurn();
		return;
	}
	
	FString AttackerName = Attacker->GetName();
	UE_LOG(LogTemp, Error, TEXT("The attacker is %s"), *AttackerName);
}

bool UEonBound_CombatManager::IsCombatantAlive(AEonBound_Character* Combatant) const
{
	// Vérifie que le combattant est valide et possède un composant GAS.
	if (!IsValid(Combatant) || Combatant->IsDead())
	{
		return false;
	}

	UAbilitySystemComponent* ASC = Combatant->GetAbilitySystemComponent();

	if (!ASC)
	{
		return false;
	}
	
	// Vérifie que le combattant possède l'attribut de santé et qu'il est supérieur à zéro.
	const FGameplayAttribute HealthAttribute = UEonBound_AttributeSet::GetHealthAttribute();

	return ASC->GetNumericAttribute(HealthAttribute) > 0.f;
}

float UEonBound_CombatManager::GetCombatantSpeed(const AEonBound_Character* Combatant) const
{
	if (!IsValid(Combatant))
	{
		return 0.f;
	}

	UAbilitySystemComponent* ASC = Combatant->GetAbilitySystemComponent();

	if (!ASC)
	{
		return 0.f;
	}

	return ASC->GetNumericAttribute(UEonBound_AttributeSet::GetSpeedAttribute());
}

void UEonBound_CombatManager::StartCurrentTurn(AEonBound_Character* Combatant)
{
	// Sécurité : un combattant mort ou invalide ne prend pas la main.
	if (!IsCombatantAlive(Combatant))
	{
		ResumeGaugeCharging();
		return;
	}

	ActiveCombatant = Combatant;
	
	EndSkillTargeting();
	
	// Avancer les cooldowns des compétences du combattant actif.
	UEonBound_AbilitySystemComponent* ASC = Cast<UEonBound_AbilitySystemComponent>(Combatant->GetAbilitySystemComponent());
	if (ASC)
	{
		ASC->AdvanceTurnCooldowns();
	}
	
	// Déterminer l'équipe du combattant.
	if (PlayerCombatants.Contains(Combatant))
	{
		SetCombatState(EEonBound_CombatState::PlayerTurn);
		
		if (CombatHUD)
		{
			CombatHUD->SetButtonVisibility(ECombatHUDState::Basic,true);
			// Le bouton Skill n'apparaît que si le personnage a une compétence
			// il est grisé tant qu'elle est en cooldown.
			CombatHUD->SetButtonVisibility(ECombatHUDState::Skill, Combatant->GetSkillTargeting() != nullptr);
			// L'overlay Ult n'apparaît que si le personnage a un ultime.
			CombatHUD->SetButtonVisibility(ECombatHUDState::Ult, Combatant->GetUltimateTargeting() != nullptr);
			CombatHUD->SetUltButtonEnabled(Combatant->CanUseUltimate());
			CombatHUD->SetSkillButtonEnabled(Combatant->CanUseSkill());
			CombatHUD->SetSkillCooldown(Combatant->GetSkillCooldownRemaining());
			const float UltCost = Combatant->GetUltimateEnergyCost();
			CombatHUD->SetEnergyDisplay(Combatant->GetEnergy(), UltCost > 0.f ? UltCost : Combatant->GetEnergyMax());
		}

		EnterIdle();
		UE_LOG(LogTemp, Warning, TEXT("[Turn] Player turn: %s"), *GetNameSafe(ActiveCombatant));
		
	}
	else if (EnemyCombatants.Contains(Combatant))
	{
		SetCombatState(EEonBound_CombatState::EnemyTurn);

		if (IsValid(SelectedTarget))
		{
			SelectedTarget->SetTargetIndicationVisibility(false);
		}

		UE_LOG(LogTemp, Warning, TEXT("[Turn] Enemy turn: %s"), *GetNameSafe(ActiveCombatant));
		StartEnemyTurn();
	}
	RefreshTurnOrderPreview();
}

void UEonBound_CombatManager::SelectFirstLivingEnemy()
{
	// Masquer l'indicateur de la cible précédente.
	if (IsValid(SelectedTarget))
	{
		SelectedTarget->SetTargetIndicationVisibility(false);
	}

	SelectedTarget = nullptr;

	// Sélectionner le premier ennemi vivant.
	for (AEonBound_Character* Enemy : EnemyCombatants)
	{
		if (IsValid(Enemy) && IsCombatantAlive(Enemy))
		{
			SelectedTarget = Enemy;
			SelectedTarget->SetTargetIndicationVisibility(CombatState == EEonBound_CombatState::PlayerTurn);
			return;
		}
	}
}

bool UEonBound_CombatManager::ValidateCombatants()
{
	if (PlayerCombatants.IsEmpty() || EnemyCombatants.IsEmpty())
	{
		UE_LOG(LogTemp, Error, TEXT("[Combat] Invalid combatants."));
		return false;
	}
	for (AEonBound_Character* Player : PlayerCombatants)
	{
		if (!IsValid(Player))
		{
			if (IsCombatantAlive(Player) && !Player->IsDead() && Player->GetAbilitySystemComponent())
			{
				UE_LOG(LogTemp, Error, TEXT("[Combat] Invalid player combatant."));
				return false;
			}
			UE_LOG(LogTemp, Error, TEXT("[Combat] Invalid player combatant."));
			return false;
		}
	}
	for (AEonBound_Character* Enemy : EnemyCombatants)
	{
		if (!IsValid(Enemy))
		{
			if (IsCombatantAlive(Enemy) && !Enemy->IsDead() && Enemy->GetAbilitySystemComponent())
			{
				UE_LOG(LogTemp, Error, TEXT("[Combat] Invalid enemy combatant."));
				return false;
			}
			UE_LOG(LogTemp, Error, TEXT("[Combat] Invalid enemy combatant."));
			return false;
		}
	}
	return true;
}

void UEonBound_CombatManager::ClearCombatTimers()
{
	if (GetWorld())
	{
		GetWorld()->GetTimerManager().ClearTimer(GaugeTimerHandle);
	}
}

void UEonBound_CombatManager::BeginSkillTargeting(ECombatCommand Slot)
{

	AEonBound_Character* Caster = ActiveCombatant;
	const bool bUltimate = (Slot == ECombatCommand::Ultimate);

	const FSkillTargeting* Targeting = nullptr;
	if (IsValid(Caster))
	{
		Targeting = bUltimate ? Caster->GetUltimateTargeting() : Caster->GetSkillTargeting();
	}

	if (!Targeting)
	{
		UE_LOG(LogTemp, Warning, TEXT("[Combat] %s n'a pas de capacité pour cet emplacement."), *GetNameSafe(Caster));
		return;
	}

	const bool bUsable = bUltimate ? Caster->CanUseUltimate() : Caster->CanUseSkill();

	if (!bUsable)
	{
		UE_LOG(LogTemp, Warning, TEXT("[Combat] Capacité indisponible (cooldown, énergie ou non donnée)."));
		return;
	}

	ActiveCommand = Slot;

	// Masquer l'indication du ciblage normal.
	if (IsValid(SelectedTarget))
	{
		SelectedTarget->SetTargetIndicationVisibility(false);
	}

	// Activer le ciblage de compétence.
	ActiveSkillTargeting = *Targeting;

	// Réinitialiser les cibles de compétence et l'aperçu.
	SkillPickedTargets.Reset();
	SkillPreviewTargets.Reset();

	// Une compétence a toujours une cible par défaut.
	if (AEonBound_Character* DefaultTarget = GetDefaultSkillTarget())
	{
		SkillPickedTargets.Add(DefaultTarget);
	}

	RefreshSkillPreview();
	RefreshTargetingCamera();

	UE_LOG(LogTemp, Warning, TEXT("[Combat] Ciblage de compétence : équipe %s, motif %d."),
		ActiveSkillTargeting.Team == ESkillTargetTeam::Ally ? TEXT("Ally") : TEXT("Enemy"),
		static_cast<int32>(ActiveSkillTargeting.Pattern));
}

void UEonBound_CombatManager::ConfirmSkill()
{
	AEonBound_Character* Caster = ActiveCombatant;

	if (!IsSkillTargeting() || CombatState != EEonBound_CombatState::PlayerTurn || !IsValid(Caster))
	{
		return;
	}

	TArray<AEonBound_Character*> Targets = ComputeSkillTargets();

	if (Targets.IsEmpty())
	{
		UE_LOG(LogTemp, Warning, TEXT("[Combat] Aucune cible choisie pour la compétence."));
		return;
	}

	Caster->SetCurrentActionTargets(Targets);
	SetCombatState(EEonBound_CombatState::ExecutingAction);
	
	// Le perso qui vient d'agir repart de zéro, puis la charge reprend.
	if (IsValid(ActiveCombatant))
	{
		ActiveCombatant->SetActionGauge(0.f);
	}

	const bool bActivated = (ActiveCommand == ECombatCommand::Ultimate) ? Caster->TryUltimate() : Caster->TrySkill();

	if (!bActivated)
	{
		UE_LOG(LogTemp, Error, TEXT("[Combat] Skill activation failed. Returning to PlayerTurn."));
		SetCombatState(EEonBound_CombatState::PlayerTurn);
		Caster->SetCurrentActionTargets(TArray<AEonBound_Character*>());
		return;
	}

	EndSkillTargeting();

	if (CombatHUD)
	{
		CombatHUD->SetButtonVisibility(ECombatHUDState::Basic, false);
		CombatHUD->SetButtonVisibility(ECombatHUDState::Skill, false);
		CombatHUD->SetButtonVisibility(ECombatHUDState::Ult, false);
	}
	
	RefreshTurnOrderPreview();
}

void UEonBound_CombatManager::EndSkillTargeting()
{
	for (AEonBound_Character* Old : SkillPreviewTargets)
	{
		if (IsValid(Old))
		{
			Old->SetTargetIndicationVisibility(false);
		}
	}

	SkillPreviewTargets.Reset();
	SkillPickedTargets.Reset();
	ActiveCommand = ECombatCommand::None;
}

void UEonBound_CombatManager::PickSkillTarget(AEonBound_Character* Clicked)
{
	if (!IsSkillTargeting() || !IsValid(Clicked) || !IsCombatantAlive(Clicked))
	{
		return;
	}

	// Vérifie que la cible cliquée appartient à l'équipe correcte.
	const TArray<TObjectPtr<AEonBound_Character>>& Team = ActiveSkillTargeting.Team == ESkillTargetTeam::Ally ? PlayerCombatants : EnemyCombatants;

	if (!Team.Contains(Clicked))
	{
		return;
	}

	switch (ActiveSkillTargeting.Pattern)
	{
	case ESkillTargetPattern::All:
		// Toute l'équipe est déjà visée : le clic ne change rien.
		return;

	case ESkillTargetPattern::MultiSelect:
		if (SkillPickedTargets.Contains(Clicked))
		{
			SkillPickedTargets.Remove(Clicked);
		}
		else if (SkillPickedTargets.Num() < ActiveSkillTargeting.MaxTargets)
		{
			SkillPickedTargets.Add(Clicked);
		}
		else
		{
			UE_LOG(LogTemp, Warning, TEXT("[Combat] Maximum de %d cibles atteint."), ActiveSkillTargeting.MaxTargets);
			return;
		}
		break;

	default:
		SkillPickedTargets.Reset();
		SkillPickedTargets.Add(Clicked);
		break;
	}

	RefreshSkillPreview();
	RefreshTargetingCamera();
}

void UEonBound_CombatManager::RefreshSkillPreview()
{
	for (AEonBound_Character* Old : SkillPreviewTargets)
	{
		if (IsValid(Old))
		{
			Old->SetTargetIndicationVisibility(false);
		}
	}

	SkillPreviewTargets.Reset();

	for (AEonBound_Character* Target : ComputeSkillTargets())
	{
		SkillPreviewTargets.Add(Target);
		Target->SetTargetIndicationVisibility(true);
	}
}

TArray<AEonBound_Character*> UEonBound_CombatManager::ComputeSkillTargets() const
{
	TArray<AEonBound_Character*> Result;

	// Détermine l'équipe à viser en fonction du ciblage de la compétence.
	const TArray<TObjectPtr<AEonBound_Character>>& Team = ActiveSkillTargeting.Team == ESkillTargetTeam::Ally ? PlayerCombatants : EnemyCombatants;

	switch (ActiveSkillTargeting.Pattern)
	{
		
	case ESkillTargetPattern::All:
		{
			for (AEonBound_Character* Member : Team)
			{
				if (IsCombatantAlive(Member))
				{
					Result.Add(Member);
				}
			}
			break;
		}

	case ESkillTargetPattern::MultiSelect:
		{
			for (AEonBound_Character* Picked : SkillPickedTargets)
			{
				if (IsCombatantAlive(Picked))
				{
					Result.Add(Picked);
				}
			}
			break;
		}

	case ESkillTargetPattern::Single:
	case ESkillTargetPattern::SingleAndAdjacent:
		{
			if (SkillPickedTargets.IsEmpty())
			{
				break;
			}

			AEonBound_Character* Center = SkillPickedTargets[0];

			if (!IsCombatantAlive(Center))
			{
				break;
			}

			AEonBound_Character* Previous = nullptr;
			AEonBound_Character* Next = nullptr;

			if (ActiveSkillTargeting.Pattern == ESkillTargetPattern::SingleAndAdjacent)
			{
				// Voisins = combattants vivants des emplacements les plus proches de chaque côté.
				for (AEonBound_Character* Member : Team)
				{
					if (Member == Center || !IsCombatantAlive(Member))
					{
						continue;
					}

					const int32 Slot = Member->GetSlotIndex();
					const int32 CenterSlot = Center->GetSlotIndex();

					if (Slot < CenterSlot && (!Previous || Slot > Previous->GetSlotIndex()))
					{
						Previous = Member;
					}
					else if (Slot > CenterSlot && (!Next || Slot < Next->GetSlotIndex()))
					{
						Next = Member;
					}
				}
			}

			if (Previous)
			{
				Result.Add(Previous);
			}
			Result.Add(Center);
			if (Next)
			{
				Result.Add(Next);
			}
			break;
		}
	}

	return Result;
}

AEonBound_Character* UEonBound_CombatManager::GetDefaultSkillTarget() const
{
	// Compétence offensive : l'ennemi déjà sélectionné, sinon le premier vivant.
	if (ActiveSkillTargeting.Team == ESkillTargetTeam::Enemy)
	{
		if (IsValid(SelectedTarget) && EnemyCombatants.Contains(SelectedTarget) && IsCombatantAlive(SelectedTarget))
		{
			return SelectedTarget;
		}

		for (AEonBound_Character* Enemy : EnemyCombatants)
		{
			if (IsCombatantAlive(Enemy))
			{
				return Enemy;
			}
		}

		return nullptr;
	}

	// Compétence de soutien : l'allié vivant qui a le moins de PV.
	AEonBound_Character* Lowest = nullptr;
	float LowestHealth = TNumericLimits<float>::Max();

	for (AEonBound_Character* Ally : PlayerCombatants)
	{
		if (!IsCombatantAlive(Ally))
		{
			continue;
		}

		const float Health = Ally->GetAbilitySystemComponent()->GetNumericAttribute(UEonBound_AttributeSet::GetHealthAttribute());

		if (Health < LowestHealth)
		{
			LowestHealth = Health;
			Lowest = Ally;
		}
	}

	return Lowest;
}

void UEonBound_CombatManager::StartGaugeCharging()
{
	UWorld* World = GetWorld();

	if (!World)
	{
		return;
	}

	// Toutes les jauges démarrent à 0.
	for (AEonBound_Character* Combatant : PlayerCombatants)
	{
		if (IsValid(Combatant))
		{
			Combatant->SetActionGauge(0.f);
		}
	}

	for (AEonBound_Character* Combatant : EnemyCombatants)
	{
		if (IsValid(Combatant))
		{
			Combatant->SetActionGauge(0.f);
		}
	}

	LastGaugeTime = World->GetTimeSeconds();
	// Démarre le timer pour mettre à jour les jauges toutes les 0,05 secondes.
	World->GetTimerManager().SetTimer(GaugeTimerHandle, this, &UEonBound_CombatManager::TickGauges, 0.05f, true);
}

void UEonBound_CombatManager::TickGauges()
{
	UWorld* World = GetWorld();

	if (!World)
	{
		return;
	}

	// Calculer le temps écoulé depuis la dernière mise à jour.
	const double Now = World->GetTimeSeconds();
	const float DeltaTime = static_cast<float>(Now - LastGaugeTime);
	LastGaugeTime = Now;

	if (CombatState == EEonBound_CombatState::Victory || CombatState == EEonBound_CombatState::Defeat)
	{
		World->GetTimerManager().ClearTimer(GaugeTimerHandle);
		return;
	}

	// On ne charge que pendant la phase d'attente.
	if (CombatState != EEonBound_CombatState::WaitingForTurn)
	{
		return;
	}

	const TArray<FSimulatedGauge> Gauges = GetGauges();
	const int32 NextIndex = FindNextToPlay(Gauges);

	if (NextIndex == INDEX_NONE)
	{
		return;
	}

	// Est-ce que le prochain arrive à 100 pendant ce tick ?
	const float TimeToReady = GetTimeToReady(Gauges[NextIndex]);
	const bool bReady = TimeToReady <= DeltaTime;

	// Si oui, on s'arrête pile à ce moment pour ne pas trop charger les autres.
	const float ChargeTime = bReady ? TimeToReady : DeltaTime;

	for (const FSimulatedGauge& Entry : Gauges)
	{
		Entry.Character->SetActionGauge(Entry.Gauge + Entry.Rate * ChargeTime);
	}

	if (bReady)
	{
		World->GetTimerManager().ClearTimer(GaugeTimerHandle);
		StartCurrentTurn(Gauges[NextIndex].Character);
	}
}

void UEonBound_CombatManager::ResumeGaugeCharging()
{
	UWorld* World = GetWorld();

	if (!World)
	{
		return;
	}

	LastGaugeTime = World->GetTimeSeconds();
	World->GetTimerManager().SetTimer(GaugeTimerHandle, this, &UEonBound_CombatManager::TickGauges, 0.05f, true);
}

void UEonBound_CombatManager::FinishTurn()
{
	
	RefreshTargetingCamera();

	SetCombatState(EEonBound_CombatState::WaitingForTurn);
	RefreshTurnOrderPreview();
	ResumeGaugeCharging();
}

TArray<AEonBound_Character*> UEonBound_CombatManager::PredictTurnOrder(int32 Count) const
{
	TArray<AEonBound_Character*> Result;
	TArray<FSimulatedGauge> Gauges = GetGauges();

	const bool bSomeoneActing = CombatState == EEonBound_CombatState::PlayerTurn|| CombatState == EEonBound_CombatState::EnemyTurn
		|| CombatState == EEonBound_CombatState::ExecutingAction;

	// Celui qui joue est affiché en premier, et sa jauge va retomber à 0.
	if (bSomeoneActing && IsValid(ActiveCombatant))
	{
		Result.Add(ActiveCombatant);

		for (FSimulatedGauge& Entry : Gauges)
		{
			if (Entry.Character == ActiveCombatant)
			{
				Entry.Gauge = 0.f;
			}
		}
	}

	while (Result.Num() < Count)
	{
		const int32 NextIndex = FindNextToPlay(Gauges);

		if (NextIndex == INDEX_NONE)
		{
			break;
		}

		// Tout le monde avance jusqu'à ce que le prochain soit prêt.
		const float Time = GetTimeToReady(Gauges[NextIndex]);

		for (FSimulatedGauge& Entry : Gauges)
		{
			Entry.Gauge = FMath::Min(Entry.Gauge + Entry.Rate * Time, UEonBound_AttributeSet::ActionGaugeMax);
		}

		Result.Add(Gauges[NextIndex].Character);
		Gauges[NextIndex].Gauge = 0.f;
	}

	return Result;
}

void UEonBound_CombatManager::RefreshTurnOrderPreview()
{
	if (!IsValid(CombatHUD))
	{
		return;
	}

	const bool bSomeoneActing = CombatState == EEonBound_CombatState::PlayerTurn
		|| CombatState == EEonBound_CombatState::EnemyTurn
		|| CombatState == EEonBound_CombatState::ExecutingAction;

	CombatHUD->UpdateTurnOrder(PredictTurnOrder(TurnPreviewCount), bSomeoneActing);
}

void UEonBound_CombatManager::AddEnemy(AEonBound_Character* Enemy)
{
	if (!IsValid(Enemy))
	{
		return;
	}

	Enemy->SetCombatManager(this);      // sinon le combat se bloque
	Enemy->SetActionGauge(0.f);
	Enemy->SetTargetIndicationVisibility(false);
	EnemyCombatants.Add(Enemy);

	RefreshTurnOrderPreview();          // il apparaît dans l'ordre des tours
}

TArray<UEonBound_CombatManager::FSimulatedGauge> UEonBound_CombatManager::GetGauges() const
{
	// Les alliés, puis les ennemis, dans une seule liste.
	TArray<AEonBound_Character*> Everyone;
	for (AEonBound_Character* Player : PlayerCombatants) { Everyone.Add(Player); }
	for (AEonBound_Character* Enemy : EnemyCombatants) { Everyone.Add(Enemy); }

	TArray<FSimulatedGauge> Gauges;

	for (AEonBound_Character* Combatant : Everyone)
	{
		if (!IsCombatantAlive(Combatant))
		{
			continue;
		}

		// Crée une entrée simulée pour chaque combattant vivant.
		FSimulatedGauge Entry;
		Entry.Character = Combatant;
		Entry.Gauge = Combatant->GetActionGauge();
		Entry.Rate = GetCombatantSpeed(Combatant) * GaugeFillRate;
		Gauges.Add(Entry);
	}

	return Gauges;
}

float UEonBound_CombatManager::GetTimeToReady(const FSimulatedGauge& Entry) const
{
	// Retourne le temps restant avant que le combattant soit prêt à agir.
	return FMath::Max(UEonBound_AttributeSet::ActionGaugeMax - Entry.Gauge, 0.f) / Entry.Rate;
}

int32 UEonBound_CombatManager::FindNextToPlay(const TArray<FSimulatedGauge>& Gauges) const
{
	int32 BestIndex = INDEX_NONE;
	float BestTime = 0.f;

	for (int32 i = 0; i < Gauges.Num(); ++i)
	{
		// Vitesse nulle : il ne jouera jamais (et on évite de diviser par 0).
		if (Gauges[i].Rate <= 0.f)
		{
			continue;
		}

		const float Time = GetTimeToReady(Gauges[i]);

		// Détermine si ce combattant est le meilleur candidat pour jouer ensuite.
		const bool bFirstFound = BestIndex == INDEX_NONE;
		const bool bSooner = Time < BestTime - 0.001f;
		const bool bSameTime = FMath::Abs(Time - BestTime) <= 0.001f;

		if (bFirstFound || bSooner || (bSameTime && Gauges[i].Rate > Gauges[BestIndex].Rate))
		{
			BestIndex = i;
			BestTime = Time;
		}
	}

	return BestIndex;
}

void UEonBound_CombatManager::EnterIdle()
{
	EndSkillTargeting();
	
	if (IsValid(SelectedTarget))
	{
		SelectedTarget->SetTargetIndicationVisibility(false);
	}
	
	SelectedTarget = nullptr;
	
	RefreshTargetingCamera();
}

void UEonBound_CombatManager::BlendCameraToBase()
{
	if (!GetWorld())
	{
		return;
	}
	
	AEonBound_PlayerControler* PlayerController = Cast<AEonBound_PlayerControler>(GetWorld()->GetFirstPlayerController());
	if (PlayerController)
	{
		AEonBound_CombatCameraActor* CameraActor = PlayerController->GetCombatCamera();
		
		if (CameraActor)
		{
			CameraActor->BlendToBase(0.6f);
		}
		else
		{
			UE_LOG(LogTemp, Warning, TEXT("BlendCameraToBase: CameraActor is nullptr"));
		}
	}
}

void UEonBound_CombatManager::GetSelectableTargets(TArray<AEonBound_Character*>& OutTargets) const
{
	OutTargets.Reset();
	
	if (IsSkillTargeting())
	{
		const TArray<TObjectPtr<AEonBound_Character>>& Team = ActiveSkillTargeting.Team == ESkillTargetTeam::Ally ? PlayerCombatants : EnemyCombatants;

		for (AEonBound_Character* Member : Team)
		{
			if (IsCombatantAlive(Member))
			{
				OutTargets.Add(Member);
			}
		}
	}
	else if (ActiveCommand == ECombatCommand::Basic)
	{
		for (AEonBound_Character* Enemy : EnemyCombatants)
		{
			if (IsCombatantAlive(Enemy))
			{
				OutTargets.Add(Enemy);
			}
		}
	}
	
	OutTargets.Sort([](const AEonBound_Character& A, const AEonBound_Character& B)
	{
		return A.GetSlotIndex() < B.GetSlotIndex();
	});
}

AEonBound_Character* UEonBound_CombatManager::GetFocusedTarget() const
{
	if (ECombatCommand::Basic == ActiveCommand)
	{
		return SelectedTarget;
	}
	else if (IsSkillTargeting() && !SkillPickedTargets.IsEmpty())
	{
		return SkillPickedTargets[0];
	}
	else
	{
		return nullptr;
	}
}

const FCombatViewPointSetup* UEonBound_CombatManager::GetActiveShot() const
{
	if (!IsValid(ActiveCombatant))
	{
		return nullptr;
	}
	
	switch (ActiveCommand)
	{
		
	case ECombatCommand::None:
		{
			return nullptr;
		}
	case ECombatCommand::Basic:
		{
			return ActiveCombatant->GetBasicShot();
		}
	case ECombatCommand::Skill:
		{
			return ActiveCombatant->GetSkillShot();
		}
	case ECombatCommand::Ultimate:
		{
			return ActiveCombatant->GetUltimateShot();
		}
	}
	return nullptr;
}

void UEonBound_CombatManager::CycleTarget(int32 Direction)
{
	if (CombatState != EEonBound_CombatState::PlayerTurn || ActiveCommand == ECombatCommand::None || !IsValid(ActiveCombatant))
	{
		return;
	}
	
	if (IsSkillTargeting() && (ActiveSkillTargeting.Pattern == ESkillTargetPattern::MultiSelect 
		|| ActiveSkillTargeting.Pattern == ESkillTargetPattern::All))
	{
		UE_LOG(LogTemp, Warning, TEXT("[Combat] Cannot cycle targets in MultiSelect or All mode."));
		return; 
	}
	
	TArray<AEonBound_Character*> SelectableTargets;
	GetSelectableTargets(SelectableTargets);
	
	if (SelectableTargets.Num() < 2)
	{
		return; // pas de cycle si une seule cible
	}
	
	AEonBound_Character* NavigationFocusTarget = GetFocusedTarget();
	
	const int32 CurrentIndex = SelectableTargets.Find(NavigationFocusTarget);
	
	// La cible en focus n'est plus dans la liste (morte, par exemple) : on prend la première.
	if (CurrentIndex == INDEX_NONE)
	{
		SetSelectedTarget(SelectableTargets[0]);
		return;
	}

	const FCombatViewPointSetup* CurrentActiveShot = GetActiveShot();
	if (CurrentActiveShot != nullptr && CurrentActiveShot->bInvertNavigation)
	{
		Direction *= -1;
	}
	
	// Cible suivante, avec retour au début ou à la fin de la liste.
	const int32 NextIndex = (CurrentIndex + Direction + SelectableTargets.Num()) % SelectableTargets.Num();

	UE_LOG(LogTemp, Warning, TEXT("[Combat] CycleTarget : %s -> %s"),
		*GetNameSafe(NavigationFocusTarget), *GetNameSafe(SelectableTargets[NextIndex]));

	SetSelectedTarget(SelectableTargets[NextIndex]);
}

FVector UEonBound_CombatManager::GetViewPointLocation(ECombatViewPoint Point) const
{
	switch (Point)
	{
	case ECombatViewPoint::Caster:
		{
			if (IsValid(ActiveCombatant))
			{
				FVector Location = ActiveCombatant->GetActorLocation();
				return Location;
			}
			return FVector(0, 0, 0);
		}
		
	case ECombatViewPoint::AllyTeam:
		{
			if (PlayerCombatants.Num() > 0)
			{
				FVector Location = FVector::ZeroVector;
				int32 Count = 0;
				for (AEonBound_Character* Ally : PlayerCombatants)
				{
					if (IsValid(Ally))
					{
						Location += Ally->GetActorLocation();
						Count++;
					}
				}
				if (Count > 0)
				{
					return Location / Count; 
				}
			}
			return FVector(0, 0, 0);
		}
	
	case ECombatViewPoint::EnemyTeam:
		{
			if (EnemyCombatants.Num() > 0)
			{
				FVector Location = FVector::ZeroVector;
				int32 Count = 0;
				for (AEonBound_Character* Enemy : EnemyCombatants)
				{
					if (IsValid(Enemy))
					{
						Location += Enemy->GetActorLocation();
						Count++;
					}
				}
				if (Count > 0)
				{
					return Location / Count;
				}
			}
		}
	}
	return FVector (0,0,0);
}

FRotator UEonBound_CombatManager::GetFormationRotation() const
{
	FVector CenterAllyTeam = GetViewPointLocation(ECombatViewPoint::AllyTeam);
	FVector CenterEnemyTeam = GetViewPointLocation(ECombatViewPoint::EnemyTeam);
	FVector Direction = CenterEnemyTeam - CenterAllyTeam;
	Direction.Z = 0.f; // Ignore la composante verticale pour la rotation.
	
	if (!Direction.IsNearlyZero())
	{
		return Direction.Rotation();
	}
	else
	{
		return FRotator::ZeroRotator;
	}
}

FCameraPoses UEonBound_CombatManager::BuildShotPose(const FCombatViewPointSetup& Setup,
	const AEonBound_Character* Focus) const
{
	FRotator ShotFrame = GetFormationRotation();
	FVector AnchorLocation = GetViewPointLocation(Setup.Anchor);
	FVector AimAtLocation = GetViewPointLocation(Setup.AimAt);
	
	FVector AnchorDirection = AimAtLocation - AnchorLocation;
	AnchorDirection.Z = 0.f;
	
	if (!AnchorDirection.IsNearlyZero(1.0f))
	{
		ShotFrame = AnchorDirection.Rotation();
	}
	
	FVector CameraLocation = AnchorLocation + ShotFrame.RotateVector(Setup.Offset);
	FVector AimPoint = AimAtLocation + ShotFrame.RotateVector(Setup.AimOffset);
	FRotator BaseRotation = (AimPoint - CameraLocation).Rotation();
	FRotator FinalRotation = BaseRotation;
	
	 
	if (IsValid(Focus) && Setup.SelectedTargetWeight > 0.f)
	{
		FRotator LookAt = (Focus->GetActorLocation() - CameraLocation).Rotation();
		
		FinalRotation = FQuat::Slerp(BaseRotation.Quaternion(), LookAt.Quaternion(), 
			Setup.SelectedTargetWeight).Rotator();
		
	}
	return FCameraPoses(CameraLocation, FinalRotation, Setup.FOV);
}

AEonBound_CombatCameraActor* UEonBound_CombatManager::GetCombatCamera() const
{
	if (!GetWorld())
	{
		return nullptr;
	}
	
	AEonBound_PlayerControler* PlayerController = Cast<AEonBound_PlayerControler>(GetWorld()->GetFirstPlayerController());
	
	if (!PlayerController)
	{
		return nullptr;
	}
	return PlayerController->GetCombatCamera();
}

void UEonBound_CombatManager::RefreshTargetingCamera()
{

	if (ActiveCommand != ECombatCommand::None && !IsValid(ActiveCombatant))
	{
		return;
	}
	
	ApplyShot(GetActiveShot());
}

void UEonBound_CombatManager::ApplyShot(const FCombatViewPointSetup* Shot)
{
	if (Shot == nullptr)
	{
		BlendCameraToBase();
	}
	else
	{
		AEonBound_CombatCameraActor* CombatCamera = GetCombatCamera();
		if (IsValid(CombatCamera))
		{
			FCameraPoses CamPose = BuildShotPose(*Shot, GetFocusedTarget());
			CombatCamera->BlendToPose(CamPose, Shot->BlendTime);
		}
	}
}
