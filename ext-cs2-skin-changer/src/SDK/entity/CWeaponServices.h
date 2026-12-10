#include "dwEntityListManager.h"

//inline uintptr_t GetActiveWeapon(const uintptr_t& pPawn)
//{
//	const uintptr_t& pWeaponServices = mem.Read<uintptr_t>(pPawn + Offsets::m_pWeaponServices);
//	//std::cout << std::hex << mem->Read<uint32_t>(pWeaponServices + Offsets::m_hActiveWeapon) << std::endl;
//	//std::cout << std::hex << mem->Read<uintptr_t>(pPawn + Offsets::m_pClippingWeapon) << std::endl;
//	return GetEntityByHandle(mem.Read<uint32_t>(pWeaponServices + Offsets::m_hActiveWeapon));
//	//return mem->Read<uintptr_t>(pPawn + Offsets::m_pClippingWeapon);
//}

//inline uintptr_t GetActiveWeapon(const uintptr_t& pPawn)
//{
//	return mem.Read<uintptr_t>(pPawn + Offsets::m_pClippingWeapon);
//}
//
inline std::vector<uintptr_t> GetWeapons(const uintptr_t& pPawn)
{
	// CRASH FIX (causa raiz do "troco de arma e o jogo fecha"):
	//   1. `const uint64_t&` ligado a temporario de mem.Read<T>() era UB -- podia
	//      ler lixo da pilha e gerar um "weaponCount" gigante.
	//   2. O codigo antigo LIA UM PONTEIRO (`weaponEntry`) e iterava sobre ele.
	//      Em CS2, C_NetworkUtlVectorBase::m_elements NAO e ponteiro: os CHandles
	//      ficam EMBUTIDOS apos size/indices (padrao CUtlVector do Source 2).
	//      O loop lia handles de memoria aleatoria -> entidades lixo -> escritas
	//      fora dos objetos do jogo. Na troca de arma o vetor e reconstruido --
	//      era exatamente ai que o jogo fechava.
	// Agora: count lido por valor e clampado, elementos inline (+0x8), e cada
	// handle validado (entidade nao-nula + defIndex plausivel) antes de entrar
	// na lista. Nenhuma escrita e feita aqui.
	std::vector<uintptr_t> weapons;
	if (!pPawn || pPawn < 0x10000) return weapons;

	const uintptr_t pWeaponServices = mem.Read<uintptr_t>(pPawn + Offsets::m_pWeaponServices);
	if (!pWeaponServices || pWeaponServices < 0x10000 || pWeaponServices > 0x7FFFFFFFFFFFULL)
		return weapons;

	// C_NetworkUtlVectorBase: m_size(int32 @+0x0), m_indices(int32 @+0x4),
	// m_elements (CHandle[] embutido @ +0x8)
	const int32_t rawCount = mem.Read<int32_t>(pWeaponServices + Offsets::m_hMyWeapons);
	if (rawCount <= 0 || rawCount > 64) // CS2: max ~64 slots; fora disso = lixo
		return weapons;

	const uintptr_t elements = pWeaponServices + Offsets::m_hMyWeapons + 0x8;

	for (int32_t i = 0; i < rawCount; i++)
	{
		const uint32_t handle = mem.Read<uint32_t>(elements + (sizeof(uint32_t) * i));
		if (handle == 0xFFFFFFFFu || handle == 0) continue; // INVALID_EHANDLE_INDEX

		const uintptr_t weapon = GetEntityByHandle(handle);
		if (!weapon || weapon < 0x10000 || weapon > 0x7FFFFFFFFFFFULL)
			continue;

		// Valida se o alvo realmente e uma arma: defIndex plausivel no item.
		const uintptr_t item = weapon + Offsets::m_AttributeManager + Offsets::m_Item;
		const uint16_t defIdx = mem.Read<uint16_t>(item + Offsets::m_iItemDefinitionIndex);
		if (defIdx == 0xFFFF || defIdx == 0 || defIdx >= 600)
			continue;

		weapons.push_back(weapon);
	}

	return weapons;
}
