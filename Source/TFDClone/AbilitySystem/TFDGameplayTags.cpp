#include "AbilitySystem/TFDGameplayTags.h"

namespace TFDGameplayTags
{
	/*
	입력
	*/
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Input_Ability_Primary, "Input.Ability.Primary", "기본 공격");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Input_Ability_Skill1, "Input.Ability.Skill1", "스킬 1 (E)");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Input_Ability_Skill2, "Input.Ability.Skill2", "스킬 2 (R)");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Input_Ability_Skill3, "Input.Ability.Skill3", "스킬 3 (T)");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Input_Ability_Ultimate, "Input.Ability.Ultimate", "궁극기 (Space)");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Input_AutoAim, "Input.AutoAim", "자동조준 토글 (Q)");

	/*
	포지션
	*/
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Role_Ranged, "Role.Ranged", "원거리 딜러");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Role_Melee, "Role.Melee", "근거리 딜러");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Role_Tank, "Role.Tank", "탱커");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Role_Support, "Role.Support", "서포터");

	/*
	상태
	*/
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Dead, "State.Dead", "사망");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Stunned, "State.Stunned", "기절");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Invincible, "State.Invincible", "무적");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_AutoAim, "State.AutoAim", "자동조준 모드 켜짐");

	/*
	쿨다운
	*/
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Cooldown, "Cooldown", "쿨다운 루트 (캐릭터별로 Cooldown.Bunny.Snipe 식으로 확장)");
}
