#include "a2x/client_dll.hpp"
#include "a2x/offsets.hpp"

#pragma once

// Offsets atualizados a partir do dump a2x/cs2-dumper de 2026-12-08
// (ext/a2x/client_dll.hpp e ext/a2x/offsets.hpp).
// Todos os valores abaixo são resolvidos diretamente do dumper — sem
// hardcoded — para que baste trocar os arquivos do a2x a cada update do CS2.
namespace Offsets
{
    constexpr std::ptrdiff_t dwEntityList = cs2_dumper::offsets::client_dll::dwEntityList;
    constexpr std::ptrdiff_t dwGameEntitySystem = cs2_dumper::offsets::client_dll::dwGameEntitySystem;
    constexpr std::ptrdiff_t dwGameEntitySystem_highestEntityIndex = cs2_dumper::offsets::client_dll::dwGameEntitySystem_highestEntityIndex;
    constexpr std::ptrdiff_t dwLocalPlayerController = cs2_dumper::offsets::client_dll::dwLocalPlayerController;
    constexpr std::ptrdiff_t dwLocalPlayerPawn = cs2_dumper::offsets::client_dll::dwLocalPlayerPawn;
    constexpr std::ptrdiff_t dwGlowManager = cs2_dumper::offsets::client_dll::dwGlowManager;
    constexpr std::ptrdiff_t dwPlantedC4 = cs2_dumper::offsets::client_dll::dwPlantedC4;
    constexpr std::ptrdiff_t dwWeaponC4 = cs2_dumper::offsets::client_dll::dwWeaponC4;

    ///////////////////////////////////////////////////////////

    constexpr std::ptrdiff_t m_pInventoryServices = cs2_dumper::schemas::client_dll::CCSPlayerController::m_pInventoryServices; // CCSPlayerController_InventoryServices* (0x810)
    constexpr std::ptrdiff_t m_unMusicID = cs2_dumper::schemas::client_dll::CCSPlayerController_InventoryServices::m_unMusicID; // uint16 (0x58)

    // m_pClippingWeapon was removed, use m_hActiveWeapon from m_pWeaponServices instead
    constexpr std::ptrdiff_t m_pWeaponServices = cs2_dumper::schemas::client_dll::C_BasePlayerPawn::m_pWeaponServices; // CPlayer_WeaponServices* (0x11E0)
    constexpr std::ptrdiff_t m_hActiveWeapon = cs2_dumper::schemas::client_dll::CPlayer_WeaponServices::m_hActiveWeapon; // CHandle<C_BasePlayerWeapon> (0x60)
    constexpr std::ptrdiff_t m_hMyWeapons = cs2_dumper::schemas::client_dll::CPlayer_WeaponServices::m_hMyWeapons; // C_NetworkUtlVectorBase<CHandle<C_BasePlayerWeapon>> (0x48)

    constexpr std::ptrdiff_t m_pClippingWeapon = m_pWeaponServices; // Compatibility: redirect to weapon services
    constexpr std::ptrdiff_t m_hHudModelArms = cs2_dumper::schemas::client_dll::C_CSPlayerPawn::m_hHudModelArms; // CHandle<C_CS2HudModelArms> (0x1B58)
    constexpr std::ptrdiff_t m_hOwnerEntity = cs2_dumper::schemas::client_dll::C_BaseEntity::m_hOwnerEntity; // CHandle<C_BaseEntity> (0x520)
    constexpr std::ptrdiff_t m_pEntity = cs2_dumper::schemas::client_dll::CEntityInstance::m_pEntity; // CEntityIdentity* (0x10)
    constexpr std::ptrdiff_t m_flags = cs2_dumper::schemas::client_dll::CEntityIdentity::m_flags; // uint32 (0x30)

    constexpr std::ptrdiff_t m_pGameSceneNode = cs2_dumper::schemas::client_dll::C_BaseEntity::m_pGameSceneNode; // CGameSceneNode* (0x330)
    constexpr std::ptrdiff_t m_pChild = cs2_dumper::schemas::client_dll::CGameSceneNode::m_pChild; // CGameSceneNode* (0x40)
    constexpr std::ptrdiff_t m_pNextSibling = cs2_dumper::schemas::client_dll::CGameSceneNode::m_pNextSibling; // CGameSceneNode* (0x48)
    constexpr std::ptrdiff_t m_pOwner = cs2_dumper::schemas::client_dll::CGameSceneNode::m_pOwner; // CEntityInstance* (0x30)

    constexpr std::ptrdiff_t m_bNeedToReApplyGloves = cs2_dumper::schemas::client_dll::C_CSPlayerPawn::m_bNeedToReApplyGloves; // bool (0x1655)
    constexpr std::ptrdiff_t m_EconGloves = cs2_dumper::schemas::client_dll::C_CSPlayerPawn::m_EconGloves; // C_EconItemView (0x1658)
    constexpr std::ptrdiff_t m_bInitialized = cs2_dumper::schemas::client_dll::C_EconItemView::m_bInitialized; // bool (0x1E8)
    constexpr std::ptrdiff_t m_bRestoreCustomMaterialAfterPrecache = cs2_dumper::schemas::client_dll::C_EconItemView::m_bRestoreCustomMaterialAfterPrecache; // bool (0x1B8)
    constexpr std::ptrdiff_t m_iEntityQuality = cs2_dumper::schemas::client_dll::C_EconItemView::m_iEntityQuality; // int32 (0x1BC)

    constexpr std::ptrdiff_t m_modelState = cs2_dumper::schemas::client_dll::CSkeletonInstance::m_modelState; // CModelState (0x150)
    constexpr std::ptrdiff_t m_MeshGroupMask = cs2_dumper::schemas::client_dll::CModelState::m_MeshGroupMask; // uint64 (0x1C8)

    constexpr std::ptrdiff_t m_nSubclassID = cs2_dumper::schemas::client_dll::C_BaseEntity::m_nSubclassID; // CUtlStringToken (0x380)
    constexpr std::ptrdiff_t m_bMeleeWeapon = cs2_dumper::schemas::client_dll::CCSWeaponBaseVData::m_bMeleeWeapon; // bool (0x71C)
    constexpr std::ptrdiff_t m_WeaponType = cs2_dumper::schemas::client_dll::CCSWeaponBaseVData::m_WeaponType; // CSWeaponType (0x520)

    constexpr std::ptrdiff_t m_nFallbackPaintKit = cs2_dumper::schemas::client_dll::C_EconEntity::m_nFallbackPaintKit; // int32 (0x1658)
    constexpr std::ptrdiff_t m_nFallbackStatTrak = cs2_dumper::schemas::client_dll::C_EconEntity::m_nFallbackStatTrak; // int32 (0x1664)
    constexpr std::ptrdiff_t m_flFallbackWear = cs2_dumper::schemas::client_dll::C_EconEntity::m_flFallbackWear; // float32 (0x1660)
    constexpr std::ptrdiff_t m_nFallbackSeed = cs2_dumper::schemas::client_dll::C_EconEntity::m_nFallbackSeed; // int32 (0x165C)
    constexpr std::ptrdiff_t m_OriginalOwnerXuidLow = cs2_dumper::schemas::client_dll::C_EconEntity::m_OriginalOwnerXuidLow; // uint32 (0x1650)

    constexpr std::ptrdiff_t m_AttributeManager = cs2_dumper::schemas::client_dll::C_EconEntity::m_AttributeManager; // C_AttributeContainer (0x1180)
    constexpr std::ptrdiff_t m_Item = cs2_dumper::schemas::client_dll::C_AttributeContainer::m_Item; // C_EconItemView (0x50)

    constexpr std::ptrdiff_t m_AttributeList = cs2_dumper::schemas::client_dll::C_EconItemView::m_AttributeList; // CAttributeList (0x208)
    constexpr std::ptrdiff_t m_NetworkedDynamicAttributes = cs2_dumper::schemas::client_dll::C_EconItemView::m_NetworkedDynamicAttributes; // CAttributeList (0x280)
    constexpr std::ptrdiff_t m_Attributes = cs2_dumper::schemas::client_dll::CAttributeList::m_Attributes; // C_UtlVectorEmbeddedNetworkVar<CEconItemAttribute> (0x8)
    constexpr std::ptrdiff_t m_iItemDefinitionIndex = cs2_dumper::schemas::client_dll::C_EconItemView::m_iItemDefinitionIndex; // uint16 (0x1BA)
    constexpr std::ptrdiff_t m_iAccountID = cs2_dumper::schemas::client_dll::C_EconItemView::m_iAccountID; // uint32 (0x1D8)
    constexpr std::ptrdiff_t m_szCustomNameOverride = cs2_dumper::schemas::client_dll::C_EconItemView::m_szCustomNameOverride; // char[161] (0x399)
    constexpr std::ptrdiff_t m_iItemIDHigh = cs2_dumper::schemas::client_dll::C_EconItemView::m_iItemIDHigh; // uint32 (0x1D0)

    constexpr std::ptrdiff_t m_pDirtyModelData = 0xD8;   // offset interno de CModelState (não exposto pelo dumper)
    constexpr std::ptrdiff_t m_DrityMeshGroupMask = 0x10; // offset relativo ao ponteiro retornado por m_pDirtyModelData

    // Model reload offsets from a2x/cs2-dumper (C_EconEntity)
    // Updated: 2026-05-08 - Verified from client_dll.hpp (namespace C_EconEntity)
    constexpr std::ptrdiff_t m_bAttachmentDirty = cs2_dumper::schemas::client_dll::C_EconEntity::m_bAttachmentDirty;    // bool   (0x1690) - Marks that attachments need reload
    constexpr std::ptrdiff_t m_nUnloadedModelIndex = cs2_dumper::schemas::client_dll::C_EconEntity::m_nUnloadedModelIndex; // int32 (0x1694) - Forces model reload (-1 = reload)
}
