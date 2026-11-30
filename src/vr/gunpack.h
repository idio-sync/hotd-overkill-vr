#pragma once
// The first-person gun read straight from a weapon's hud pack (<level>_hud_<weapon>.pc), for the
// mini-games, which load no weapon model of their own (src/mod/gunmodel.cpp). Pure and Windows-free
// so it can be unit tested; every read is bounds-checked, and a pack that is not laid out as
// expected gives an error string, never a read past its buffer.
//
// The pack (BlitzTech .pc, little-endian; docs/findings-probe.md "The weapon model"):
//   file:  a 0x190-byte header (+0x140 compressed size, +0x144 inflated size), then one zlib stream.
//   image: a resource table of 5-dword rows {x, hash, size, name offset, type} (type 0 VSHR, 4 PSHR,
//          8 TEXR, 0xC ACTR, 0x10 MTRL, 0x14 VTXD), the names after it (16-byte aligned); a
//          resource sits at x * 16 - 0x190 and starts with {?, ?, hash, size}.
//   ACTR:  +0x28 node, node +0xB0 mesh, +0x6C name (offsets within the ACTR). Mesh: +0 vertex
//          count, +4 vertex data, +0x0C primitive groups {count, material, texture list} (the
//          list's count is the dword before it; texture name hashes), +0x44 index count, +0x48
//          index data (16-bit), +0x60 the vertex format's name hash.
//   TEXR:  +0x20 width, height (16-bit), +0x24 format, +0x2A mip count; the mips from +0x40,
//          largest first, tightly packed, filling the resource exactly.
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace hv::vr {

// The engine's name hash (HOTD_NG.exe 0x688020): CRC-32 MSB first (polynomial 0x04C11DB7), initial
// value 0, no final xor, of the name lower-cased (ASCII). The pack's resource hashes are those of
// the resources' names ("gunarms_magnum"), the weapon data's of its entities' ("MagnumMesh").
uint32_t bt_hash(const char* name);

enum class TexFormat : uint8_t { unknown, dxt1, dxt3, dxt5 };
// The pack's texture format codes: 0x12 DXT1, 0x14 DXT3, 0x16 DXT5 (the resident textures of the
// same names are DXT1/DXT3/DXT5 D3D textures). Anything else is unknown.
TexFormat tex_format(uint32_t code);
const char* tex_format_name(TexFormat f);
// Bytes of one mip level `w` x `h` (block-compressed: 4x4 blocks of 8 or 16 bytes), and of one row
// of blocks; 0 for an unknown format.
uint32_t mip_bytes(TexFormat f, uint32_t w, uint32_t h);
uint32_t mip_row_bytes(TexFormat f, uint32_t w);

struct PackTexture {
    uint32_t hash = 0;
    std::string name;
    uint32_t code = 0;
    TexFormat fmt = TexFormat::unknown;
    uint32_t w = 0, h = 0, levels = 0;
    std::vector<uint8_t> bytes;        // every mip, largest first
    std::vector<uint32_t> level_off;   // each mip's offset in bytes
};

struct PackMesh {
    std::string name;                 // the ACTR's own name ("GunArms_Magnum")
    uint32_t nv = 0, stride = 0, nidx = 0;
    std::vector<uint8_t> vertices;    // nv * stride bytes, the game's vertex layout as is
    std::vector<uint16_t> indices;    // a triangle list, every index below nv
    int tex[3] = {-1, -1, -1};        // diffuse, normal map, specular: into PackGun::textures (-1: none)
};

struct PackGun {
    PackMesh gun, clip;
    bool has_clip = false;
    std::vector<PackTexture> textures;  // shared by the gun and its _Clip
    size_t resources = 0;               // rows in the pack's resource table
};

constexpr size_t kPackHeader = 0x190;
constexpr size_t kPackMaxImage = 64u << 20;  // a weapon pack inflates to ~1.5 MB

// The nine weapons' packs. A weapon's data block (cWeapon+4) names its HUD entities by hash in its
// (hash, 0, entity*) triples, the same in story levels and mini-games: +0x58 its assets
// ("HUD_Pistol_MagnumAssets"), +0x64 its mesh entity ("MagnumMesh"), +0x70 its magazine's
// ("MagnumClipMesh"). In a story level the mesh entity's actor is the GunArms_<Weapon> ACTR of the
// weapon's pack; a mini-game makes no such entities, so the mod finds the weapon by the mesh
// entity's hash and reads the actor from the pack itself.
struct PackWeapon {
    const char* key;     // gunmodel.cpp's kDefs key
    const char* actor;   // the pack's ACTR ("GunArms_Magnum"; its magazine is <actor>_Clip)
    const char* entity;  // the weapon data's mesh entity ("MagnumMesh")
    const char* pack;    // the pack's name after "<level>_hud_" ("pistol_magnum")
};
const std::vector<PackWeapon>& pack_weapons();
const PackWeapon* pack_weapon_by_entity_hash(uint32_t hash);  // null: not one of the nine
// The story levels' file prefixes, first level first: every level ships the same weapon packs
// (they inflate to identical bytes), so any copy will do.
const std::vector<const char*>& pack_levels();

// The vertex formats the mod's gun shader takes, by name hash, and their strides.
uint32_t vertex_stride(uint32_t format_hash);

// Inflates a pack file (its header's sizes checked against the file and the stream).
bool pack_inflate(const uint8_t* file, size_t size, std::vector<uint8_t>* image, std::string* err);
// The actor `actor` ("GunArms_Magnum") from an inflated image, and `actor`_Clip if the pack has
// one, with their textures.
bool pack_read_gun(const std::vector<uint8_t>& image, const char* actor, PackGun* out, std::string* err);

}  // namespace hv::vr
