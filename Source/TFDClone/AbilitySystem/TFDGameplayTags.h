// 공통 GameplayTags

/*
규칙
- 공통 태그(Input / Role / State / Cooldown 루트)는 이 파일에서만 추가한다.
- 스킬·쿨다운 태그는 각자 캐릭터 이름 아래에 만든다. 예) Ability.<name>.Snipe, Cooldown.<name>.Snipe
- Role(포지션)은 역할 분류용이다. 한 포지션에 캐릭터가 여러 명일 수 있으므로 스킬 이름공간으로 쓰지 않는다.
- Character.<이름> 태그는 캐릭터 이름 확정 후 이 파일에 추가한다.
- 입력 태그는 키 이름이 아니라 슬롯 이름(Skill1/2/3)을 쓴다. 키 배치는 IMC에서만 바꾼다.
*/

#pragma once

#include "NativeGameplayTags.h"

namespace TFDGameplayTags
{
	/*
	입력
	*/
	TFDCLONE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Input_Ability_Primary); // 좌클릭 기본 공격
	TFDCLONE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Input_Ability_Skill1); // E
	TFDCLONE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Input_Ability_Skill2); // R
	TFDCLONE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Input_Ability_Skill3); // T
	TFDCLONE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Input_AutoAttack); // Q (조준+발사)(Ability 아님)

	/*
	포지션
	*/
	TFDCLONE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Role_Ranged);
	TFDCLONE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Role_Melee);
	TFDCLONE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Role_Tank);
	TFDCLONE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Role_Healer);

	/*
	상태
	*/
	TFDCLONE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Dead);
	TFDCLONE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Stunned);
	TFDCLONE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Invincible);
	TFDCLONE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_SelectingUpgrade); // 레벨업 스킬 선택 중 (개인 무적, 스킬 사용 불가)
	TFDCLONE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_AutoAttack); // 자동 공격 켜짐

	/*
	쿨타임
	*/
	TFDCLONE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Cooldown);
	
	/*
	 SetByCaller
	*/
	TFDCLONE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(SetByCaller_Damage);
	TFDCLONE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(SetByCaller_Exp);
	TFDCLONE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(SetByCaller_Cooldown);
}
