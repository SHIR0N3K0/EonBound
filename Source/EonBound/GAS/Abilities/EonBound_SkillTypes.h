#pragma once

#include "CoreMinimal.h"
#include "EonBound_SkillTypes.generated.h"

// Qui la compétence peut viser.
UENUM(BlueprintType)
enum class ESkillTargetTeam : uint8
{
	Enemy,
	Ally
};

// Combien de cibles et comment elles sont choisies.
UENUM(BlueprintType)
enum class ESkillTargetPattern : uint8
{
	Single,
	SingleAndAdjacent,
	MultiSelect,
	All
};

USTRUCT(BlueprintType)
struct FSkillTargeting
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	ESkillTargetTeam Team = ESkillTargetTeam::Enemy;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	ESkillTargetPattern Pattern = ESkillTargetPattern::Single;

	// Utilisé seulement par MultiSelect.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (ClampMin = "1", EditCondition = "Pattern == ESkillTargetPattern::MultiSelect"))int32 MaxTargets = 2;
};

UENUM(BlueprintType)
enum class ECombatViewPoint : uint8
{
	Caster,
	AllyTeam,
	EnemyTeam
};

USTRUCT(BlueprintType)
struct FCombatViewPointSetup
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera")
	ECombatViewPoint Anchor = ECombatViewPoint::Caster;
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera")
	FVector Offset = FVector(-480, 250, 100);
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera")
	ECombatViewPoint AimAt = ECombatViewPoint::EnemyTeam;
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera")
	FVector AimOffset = FVector(0, 0, 0);
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera", meta = (ClampMin = "0", ClampMax = "1"))
	float SelectedTargetWeight = 0.25f;
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera", meta = (ClampMin = "10", ClampMax = "120"))
	float FOV = 60.0f;
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera", meta = (ClampMin = "0"))
	float BlendTime = 0.6f;
	
	// Inverse la direction de navigation du curseur (gauche/droite).
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera")
	bool bInvertNavigation = false;
};