#include "AbilitySystem/TFDGameplayTags.h"

namespace TFDGameplayTags
{
	/*
	입력
	*/
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Input_Ability_Primary, "Input.Ability.Primary", "기본 공격 (좌클릭)");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Input_Ability_Skill1, "Input.Ability.Skill1", "스킬 1 (E)");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Input_Ability_Skill2, "Input.Ability.Skill2", "스킬 2 (R)");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Input_Ability_Skill3, "Input.Ability.Skill3", "스킬 3 (T)");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Input_AutoAttack, "Input.AutoAttack", "자동 공격 토글 (Q)");

	/*
	포지션
	*/
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Role_Ranged, "Role.Ranged", "원거리 딜러");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Role_Melee, "Role.Melee", "근거리 딜러");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Role_Tank, "Role.Tank", "탱커");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Role_Healer, "Role.Healer", "힐러");

	/*
	상태
	*/
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Dead, "State.Dead", "사망");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Stunned, "State.Stunned", "기절");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Invincible, "State.Invincible", "무적");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_SelectingUpgrade, "State.SelectingUpgrade", "레벨업 스킬 선택 중 (개인 무적, 스킬 사용 불가)");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_AutoAttack, "State.AutoAttack", "자동 공격 켜짐");

	/*
	쿨다운
	*/
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Cooldown, "Cooldown", "쿨다운 루트 (캐릭터별로 Cooldown.Bunny.Snipe 식으로 확장)");
	
	/*
    SetByCaller
    */
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(SetByCaller_Damage, "SetByCaller.Damage", "데미지 수치");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(SetByCaller_Exp, "SetByCaller.Exp", "경험치 수치");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(SetByCaller_Cooldown, "SetByCaller.Cooldown", "쿨타임 시간");
}
