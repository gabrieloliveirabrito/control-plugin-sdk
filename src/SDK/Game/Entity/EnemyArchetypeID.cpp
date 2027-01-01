#include "EnemyArchetypeID.h"

#include <SDK/Core/Logger.h>

#include <iterator>

// Static catalog of enemy archetype GlobalIDs extracted from the
// type-77 record table in ep100-000-generic.rmdp.
// Source: reverse-engineering/investigations/2026-12-30-enemy-archetypes.tsv
namespace
{
    struct CatalogEntry
    {
        std::uint64_t gid;
        const char *path;
    };

    // NOLINTNEXTLINE(readability-identifier-naming)
    constexpr CatalogEntry kCatalogData[] = {
        { 0x212B12C103D4404Dull, "ag\\enemies\\guard_base__miniboss" },
        { 0x162012DC0F94404Dull, "ag\\enemies\\guard_elite" },
        { 0x1397A85E6D5BC04Dull, "ag\\enemies\\ranger_elite__miniboss" },
        { 0x3D9CA4F2EA80004Dull, "ag\\enemies\\guard_base__10___astral_plane__miniboss__astral_plane_bullpup_rifle" },
        { 0x3C24BB97B029004Dull, "ag\\enemies\\guard_base__miniboss__hiss_male_agent" },
        { 0x1BFB1571C35DC04Dull, "ag\\enemies\\ranger_base__miniboss" },
        { 0x3C63CDECE110404Dull, "ag\\enemies\\knight_base" },
        { 0x0F9960248170C04Dull, "ag\\enemies\\ranger_base__nonlootable__astralplane__astral_plane_rpg" },
        { 0x276F8FD14605004Dull, "ag\\enemies\\ranger_ultra__miniboss__astralplane" },
        { 0x21EDC5A49D1B004Dull, "ag\\enemies\\astral_flyer" },
        { 0x0688AD494400C04Dull, "ag\\enemies\\tempest_elite__miniboss" },
        { 0x39B319F763DE004Dull, "ag\\enemies\\enraged_base" },
        { 0x09A1A7B6B0D7004Dull, "ag\\enemies\\ranger_elite__4___bureau__ai_follower" },
        { 0x1053E4AD1B06004Dull, "ag\\enemies\\drifter_charge" },
        { 0x208A3DEC6333C04Dull, "ag\\enemies\\guard_base__hiss_male_default_hatless" },
        { 0x1377CA6F1FB3404Dull, "ag\\enemies\\knight_base__chaingun_miniboss__chain_gun" },
        { 0x199328B2E366404Dull, "ag\\enemies\\master" },
        { 0x3F49A65CD8A8804Dull, "ag\\enemies\\guard_elite__10___astral_plane__miniboss__astralplane__astral_plane_pump_action_shotgun" },
        { 0x158C9E3CF9B3404Dull, "ag\\enemies\\ranger_base__10___astral_plane__miniboss__astralplane__astral_plane_smg" },
        { 0x0B222FD7C67B804Dull, "ag\\enemies\\drifter_hybrid" },
        { 0x1D7B73E38B49804Dull, "ag\\enemies\\ranger_base" },
        { 0x13961F04654BC04Dull, "ag\\enemies\\ranger_elite" },
        { 0x067620C69C0D004Dull, "ag\\enemies\\drifter_launch__miniboss" },
        { 0x3612C99E427AC04Dull, "ag\\enemies\\moldwalker_base" },
        { 0x0C9D98E5AF32804Dull, "ag\\enemies\\ranger_base__astralplane__astral_plane_rpg" },
        { 0x0156F61806D8004Dull, "ag\\enemies\\guard_base__hiss_male_research" },
        { 0x301E36AAA158804Dull, "ag\\enemies\\moldwalker_base__astralplane" },
        { 0x2482FF03F491404Dull, "ag\\enemies\\drifter_charge__miniboss" },
        { 0x1A6AAE833806804Dull, "ag\\enemies\\ranger_ultra__astralplane" },
        { 0x368CEACBDF8B804Dull, "ag\\enemies\\ranger_ultra" },
        { 0x29C33EFB4D27C04Dull, "ag\\enemies\\guard_elite__astralplane__astral_plane_pump_action_shotgun" },
        { 0x32DA93902E84004Dull, "ag\\enemies\\ranger_base__nonlootable__astralplane__astral_plane_smg" },
        { 0x2AB7BA17F1CD004Dull, "ag\\enemies\\ranger_base__hostile_male02" },
        { 0x3E536E6C19E2C04Dull, "ag\\enemies\\ranger_base__miniboss__hostile_male02" },
        { 0x1184F2492F98004Dull, "ag\\enemies\\ranger_base__miniboss__hostile_female_smg__smg" },
        { 0x13545D964C77804Dull, "ag\\enemies\\guard_elite__miniboss" },
        { 0x133F440600F2004Dull, "ag\\enemies\\guard_base__hiss_male_default_3" },
        { 0x290274EDD688804Dull, "ag\\enemies\\guard_base__nonlootable__astralplane__astral_plane_bullpup_rifle" },
        { 0x0F4D06826577C04Dull, "ag\\enemies\\ranger_ultra__10___astral_plane__miniboss__astralplane" },
        { 0x2EF534C8135B404Dull, "ag\\enemies\\guard_base__hiss_male_default_hatless_2" },
        { 0x19C1B4602A69804Dull, "ag\\enemies\\runner_base" },
        { 0x13DF2DBE2891404Dull, "ag\\enemies\\ranger_base__compel_tutorial__astralplane__astral_plane_rpg" },
        { 0x37BB9D90372A404Dull, "ag\\enemies\\guard_base__hiss_male__default_2" },
        { 0x12655F4B7734004Dull, "ag\\enemies\\guard_base__hiss_female_default" },
        { 0x046832A904C5004Dull, "ag\\enemies\\turretbullet_base" },
        { 0x2945BF80D1A1C04Dull, "ag\\enemies\\guard_elite__default_2" },
        { 0x14CB5999ED78404Dull, "ag\\enemies\\knight_base__miniboss" },
        { 0x135AB1504160804Dull, "ag\\enemies\\ranger_elite__miniboss__astralplane" },
        { 0x303683214820404Dull, "ag\\enemies\\ranger_base__miniboss__smg" },
        { 0x2FE7B95ABBED004Dull, "ag\\enemies\\ranger_base__miniboss__hostile_female_smg_2__smg" },
        { 0x31370EC309CC804Dull, "ag\\enemies\\ranger_ultra__miniboss" },
        { 0x1B1E340C2921804Dull, "ag\\enemies\\ranger_base__hostile_male03" },
        { 0x160470D5F7B2404Dull, "ag\\enemies\\ranger_base__nonlootable__compel_tutorial__astralplane__astral_plane_smg" },
        { 0x032CD81C73A5C04Dull, "ag\\enemies\\guard_elite__miniboss__astralplane__astral_plane_pump_action_shotgun" },
        { 0x317DD7DAF480004Dull, "ag\\enemies\\tempest_base" },
        { 0x19FF585FBC02C04Dull, "ag\\enemies\\guard_base__miniboss__astralplane__astral_plane_bullpup_rifle" },
        { 0x25963A0908D9804Dull, "ag\\enemies\\healer_orb_base" },
        { 0x1E27B28897C6004Dull, "ag\\enemies\\moldwalker_base__10___astral_plane__astralplane" },
        { 0x2FD77FBC65C6404Dull, "ag\\enemies\\moldwalker_base__default_mirrored" },
        { 0x1DE054DD0EB9004Dull, "ag\\enemies\\guard_base__astralplane__astral_plane_bullpup_rifle" },
        { 0x1B12D5AA8DC9C04Dull, "ag\\enemies\\ranger_base__hostile_female_smg__smg" },
        { 0x12564E5869E9004Dull, "ag\\enemies\\guard_base__hiss_male_default_hatless_3" },
        { 0x1CB9F009937C804Dull, "ag\\enemies\\guard_base__miniboss__hiss_male_agent03" },
        { 0x15C76EF6C261804Dull, "ag\\enemies\\marksman_base" },
        { 0x3004A92B34DB004Dull, "ag\\enemies\\enraged_base__flying" },
        { 0x0B74B590F6F9C04Dull, "ag\\enemies\\master_elite" },
        { 0x13428F59B4A7C04Dull, "ag\\enemies\\guard_base__miniboss__hiss_male_agent02" },
        { 0x10510A0A6402004Dull, "ag\\enemies\\knight_base__chain_gun" },
        { 0x15A9E852B0D1C04Dull, "ag\\enemies\\ranger_base__10___astral_plane__astralplane__astral_plane_smg" },
        { 0x38422E834350804Dull, "ag\\enemies\\ranger_elite__10___astral_plane__miniboss__astralplane" },
        { 0x00BC0B284DF1404Dull, "ag\\enemies\\drifter_hybrid__miniboss" },
        { 0x00C0406D78AC404Dull, "ag\\enemies\\guard_base__hiss_female_default_2" },
        { 0x10AC6C33B3BFC04Dull, "ag\\enemies\\tempest_elite" },
        { 0x25E7BDC4CA84404Dull, "ag\\enemies\\ranger_base__miniboss__hostile_male03" },
        { 0x292F3E73C815804Dull, "ag\\enemies\\ranger_base__hostile_male_smg__smg" },
        { 0x082237D4C616C04Dull, "ag\\enemies\\ranger_base__miniboss__hostile_male_smg__smg" },
        { 0x272F068A8AC6C04Dull, "ag\\enemies\\marksman_elite" },
        { 0x0E600BF543ED804Dull, "ag\\enemies\\marksman_base__marksman03" },
        { 0x191FC4C56246004Dull, "ag\\enemies\\drifter_launch" },
        { 0x371121FCA3D3004Dull, "ag\\enemies\\marksman_base__marksman02" },
        { 0x3FC9EBDAF179004Dull, "ag\\enemies\\guard_base__10___astral_plane__astralplane__astral_plane_bullpup_rifle" },
        { 0x30AACF87B992004Dull, "ag\\enemies\\ranger_elite__10___astral_plane__astralplane" },
        { 0x0D25A0B54838C04Dull, "ag\\enemies\\ranger_base__10___astral_plane__miniboss__astralplane__astral_plane_rpg" },
        { 0x35029166D7A1004Dull, "ag\\enemies\\guard_base" },
        { 0x140459AB2272C04Dull, "ag\\enemies\\ranger_flying" },
        { 0x04758966F807C04Dull, "ag\\enemies\\ranger_base__astralplane__astral_plane_smg" },
        { 0x1368B33ACDE4404Dull, "ag\\enemies\\ranger_elite__astralplane" },
        { 0x3DEED66523A4404Dull, "ag\\enemies\\knight_base__miniboss__chain_gun" },
        { 0x23E871692E46804Dull, "ag\\enemies\\tempest_base__miniboss" },
        { 0x0E389E9D573C804Dull, "ag\\enemies\\moldturret_base" },
        { 0x308CC060AC4D004Dull, "ag\\enemies\\master__expedition_copy" },
        { 0x277839D6C353804Dull, "ag\\enemies\\ranger_base__10___astral_plane__astralplane__astral_plane_rpg" },
        { 0x18E6BEAA1689804Dull, "ag\\enemies\\ranger_base__compel_tutorial__astralplane__astral_plane_smg" },
        { 0x0925C9D57DB4004Dull, "ag\\enemies\\ranger_ultra__10___astral_plane__astralplane" },
        { 0x185C0C8B293D004Dull, "ag\\enemies\\ranger_base__smg" },
        { 0x2B4E28A03FCF404Dull, "ag\\enemies\\guard_elite__10___astral_plane__astralplane__astral_plane_pump_action_shotgun" },
        { 0x1964B9F3A109C04Dull, "ag\\enemies\\ranger_base__hostile_female_smg_2__smg" },
    };

    const std::unordered_map<std::uint64_t, std::string> &GetCatalog()
    {
        static const std::unordered_map<std::uint64_t, std::string> catalog = []()
        {
            std::unordered_map<std::uint64_t, std::string> map;
            map.reserve(std::size(kCatalogData));
            for (const CatalogEntry &entry : kCatalogData)
                map.emplace(entry.gid, entry.path);
            return map;
        }();
        return catalog;
    }
}

std::string EnemyArchetypeID::ToPath(std::uint64_t gid)
{
    const auto &catalog = GetCatalog();
    const auto it = catalog.find(gid);
    return it != catalog.end() ? it->second : std::string();
}

bool EnemyArchetypeID::IsKnown(std::uint64_t gid)
{
    return GetCatalog().find(gid) != GetCatalog().end();
}

void EnemyArchetypeID::Initialize()
{
    static Logger logger("EnemyArchetypeID");
    logger.Info(
        "EnemyArchetypeID catalog initialized: %zu entries",
        GetCatalog().size());
}
