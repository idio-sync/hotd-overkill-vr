#include "gunpack.h"

#include <cstdarg>
#include <cstdio>
#include <cstring>

#include "../../third_party/miniz/miniz.h"

namespace hv::vr {

uint32_t bt_hash(const char* name) {
    static const auto table = [] {
        struct T {
            uint32_t v[256];
        } t{};
        for (uint32_t i = 0; i < 256; ++i) {
            uint32_t c = i << 24;
            for (int k = 0; k < 8; ++k) c = (c & 0x80000000u) ? (c << 1) ^ 0x04C11DB7u : c << 1;
            t.v[i] = c;
        }
        return t;
    }();
    uint32_t h = 0;
    for (const unsigned char* p = reinterpret_cast<const unsigned char*>(name ? name : ""); *p; ++p) {
        unsigned char ch = *p;
        if (ch >= 'A' && ch <= 'Z') ch = static_cast<unsigned char>(ch + 0x20);
        h = (h << 8) ^ table.v[((h >> 24) ^ ch) & 0xFF];
    }
    return h;
}

TexFormat tex_format(uint32_t code) {
    switch (code) {
    case 0x12: return TexFormat::dxt1;
    case 0x14: return TexFormat::dxt3;
    case 0x16: return TexFormat::dxt5;
    default: return TexFormat::unknown;
    }
}

const char* tex_format_name(TexFormat f) {
    switch (f) {
    case TexFormat::dxt1: return "DXT1";
    case TexFormat::dxt3: return "DXT3";
    case TexFormat::dxt5: return "DXT5";
    default: return "unknown";
    }
}

uint32_t mip_row_bytes(TexFormat f, uint32_t w) {
    if (f == TexFormat::unknown) return 0;
    return ((w + 3) / 4 ? (w + 3) / 4 : 1) * (f == TexFormat::dxt1 ? 8u : 16u);
}

uint32_t mip_bytes(TexFormat f, uint32_t w, uint32_t h) {
    const uint32_t rows = (h + 3) / 4 ? (h + 3) / 4 : 1;
    return mip_row_bytes(f, w) * rows;
}

const std::vector<PackWeapon>& pack_weapons() {
    // Entity names: the story levels' world files (<level>_fet.pc), 2026-11-29.
    static const std::vector<PackWeapon> w = {
        {"magnum", "GunArms_Magnum", "MagnumMesh", "pistol_magnum"},
        {"gold_magnum", "GunArms_Gwendalin", "GoldMagnumMesh", "pistol_gold_magnum"},
        {"handcannon", "GunArms_HandCannon", "HandCannonMesh", "pistol_handcannon"},
        {"pump", "GunArms_ShotgunPump", "ShotgunPumpMesh", "shotgun_12gaugepump"},
        {"autoshotgun", "GunArms_ShotGunAuto", "ShotgunAutoMesh", "shotgun_auto"},
        {"smg", "GunArms_SMG", "MachinePistolMesh", "mg_machinepistol"},
        {"rifle", "GunArms_AssaultRifle", "AssaultRifleMesh", "mg_assaultrifle"},
        {"minigun", "GunArms_Minigun", "MinigunMesh", "minigun"},
        {"crossbow", "GunArms_CrossBow", "CrossbowMesh", "crossbow"},
    };
    return w;
}

const PackWeapon* pack_weapon_by_entity_hash(uint32_t hash) {
    for (const PackWeapon& w : pack_weapons())
        if (bt_hash(w.entity) == hash) return &w;
    return nullptr;
}

const std::vector<const char*>& pack_levels() {
    static const std::vector<const char*> l = {"l1_plantation_house", "l2_hospital", "l3_carnival", "l4_train", "l5_swamps",
                                               "l6_prison", "l7_labs", "l8_strip_club", "l9_factory"};
    return l;
}

uint32_t vertex_stride(uint32_t format_hash) {
    // vf_stock_staticsinglenormalmapped: position, normal, colour, uv, tangent (every gun and _Clip
    // in the nine weapon packs, 2026-11-29).
    static const uint32_t stock = bt_hash("vf_stock_staticsinglenormalmapped");
    return format_hash == stock ? 52 : 0;
}

namespace {

bool fail(std::string* err, const char* fmt, ...) {
    char buf[256];
    va_list a;
    va_start(a, fmt);
    vsnprintf(buf, sizeof buf, fmt, a);
    va_end(a);
    if (err) *err = buf;
    return false;
}

// A bounds-checked view of the inflated image.
struct View {
    const uint8_t* p;
    size_t n;
    bool has(uint64_t off, uint64_t len) const { return off <= n && len <= n - off; }
    bool u32(uint64_t off, uint32_t* v) const {
        if (!has(off, 4)) return false;
        *v = uint32_t(p[off]) | uint32_t(p[off + 1]) << 8 | uint32_t(p[off + 2]) << 16 | uint32_t(p[off + 3]) << 24;
        return true;
    }
    bool u16(uint64_t off, uint32_t* v) const {
        if (!has(off, 2)) return false;
        *v = uint32_t(p[off]) | uint32_t(p[off + 1]) << 8;
        return true;
    }
    // A NUL-terminated name of at most 255 characters.
    bool cstr(uint64_t off, std::string* s) const {
        if (off >= n) return false;
        for (uint64_t i = off; i < n && i - off < 256; ++i)
            if (!p[i]) {
                s->assign(reinterpret_cast<const char*>(p + off), size_t(i - off));
                return true;
            }
        return false;
    }
};

enum : uint32_t { kVSHR = 0, kPSHR = 4, kTEXR = 8, kACTR = 0xC, kMTRL = 0x10, kVTXD = 0x14 };

struct Row {
    uint32_t x, hash, size, noff, type;
    uint64_t off;  // the resource within the image
};

bool read_table(const View& v, std::vector<Row>* rows, std::string* err) {
    rows->clear();
    for (uint64_t o = 0;; o += 20) {
        Row r{};
        if (!v.u32(o, &r.x) || !v.u32(o + 4, &r.hash) || !v.u32(o + 8, &r.size) || !v.u32(o + 12, &r.noff) || !v.u32(o + 16, &r.type))
            return fail(err, "resource table runs past the image (%zu rows)", rows->size());
        if ((r.type > kVTXD || r.type % 4) || r.noff > 0x10000 || r.hash == 0) break;
        if (rows->size() >= 4096) return fail(err, "resource table longer than 4096 rows");
        rows->push_back(r);
    }
    if (rows->empty()) return fail(err, "no resource table");
    const uint64_t names = (rows->size() * 20 + 15) & ~uint64_t(15);
    for (Row& r : *rows) {
        if (uint64_t(r.x) * 16 < kPackHeader) return fail(err, "resource %08X before the image (x %X)", r.hash, r.x);
        r.off = uint64_t(r.x) * 16 - kPackHeader;
        if (!v.has(r.off, r.size) || r.size < 16) return fail(err, "resource %08X (%X bytes at %llX) outside the image", r.hash, r.size, (unsigned long long)r.off);
        uint32_t h = 0, s = 0;
        v.u32(r.off + 8, &h), v.u32(r.off + 12, &s);
        if (h != r.hash || s != r.size) return fail(err, "resource %08X: its header says %08X, %X bytes", r.hash, h, s);
        std::string name;
        if (!v.cstr(names + r.noff, &name)) return fail(err, "resource %08X: its name is outside the image", r.hash);
    }
    return true;
}

const Row* find_row(const std::vector<Row>& rows, uint32_t type, uint32_t hash) {
    for (const Row& r : rows)
        if (r.type == type && r.hash == hash) return &r;
    return nullptr;
}

bool read_texture(const View& v, const Row& r, PackTexture* t, std::string* err) {
    uint32_t w = 0, h = 0, levels = 0;
    v.u16(r.off + 0x20, &w), v.u16(r.off + 0x22, &h), v.u32(r.off + 0x24, &t->code);
    if (r.size < 0x40) return fail(err, "texture %08X: %X bytes, no room for its header", r.hash, r.size);
    levels = v.p[r.off + 0x2A];
    t->hash = r.hash, t->w = w, t->h = h, t->levels = levels;
    t->fmt = tex_format(t->code);
    if (t->fmt == TexFormat::unknown) return fail(err, "texture %08X: unknown format %X", r.hash, t->code);
    if (!w || !h || w > 4096 || h > 4096) return fail(err, "texture %08X: size %ux%u", r.hash, w, h);
    uint32_t max_levels = 1;
    while ((w >> max_levels) || (h >> max_levels)) ++max_levels;
    if (!levels || levels > max_levels) return fail(err, "texture %08X: %u mips for %ux%u", r.hash, levels, w, h);
    uint64_t total = 0;
    t->level_off.clear();
    for (uint32_t k = 0; k < levels; ++k) {
        const uint32_t mw = (w >> k) ? (w >> k) : 1, mh = (h >> k) ? (h >> k) : 1;
        t->level_off.push_back(uint32_t(total));
        total += mip_bytes(t->fmt, mw, mh);
    }
    if (total != uint64_t(r.size) - 0x40)
        return fail(err, "texture %08X: %ux%u %s with %u mips is %llu bytes, the resource holds %u", r.hash, w, h, tex_format_name(t->fmt), levels,
                    (unsigned long long)total, r.size - 0x40);
    t->bytes.assign(v.p + r.off + 0x40, v.p + r.off + 0x40 + total);
    return true;
}

// One ACTR's mesh. Offsets inside the ACTR are checked against the ACTR's own extent.
bool read_mesh(const View& img, const std::vector<Row>& rows, const Row& r, const char* actor, PackGun* gun, PackMesh* m, std::string* err) {
    const View a{img.p + r.off, r.size};
    uint32_t name_off = 0, node = 0, mesh = 0;
    if (!a.u32(0x6C, &name_off) || !a.cstr(name_off, &m->name)) return fail(err, "%s: its name is outside the actor", actor);
    if (bt_hash(m->name.c_str()) != r.hash) return fail(err, "%s: the actor is named \"%s\"", actor, m->name.c_str());
    if (!a.u32(0x28, &node) || !a.u32(uint64_t(node) + 0xB0, &mesh)) return fail(err, "%s: node %X outside the actor", actor, node);
    uint32_t nv = 0, voff = 0, goff = 0, nidx = 0, ioff = 0, vfmt = 0;
    if (!a.u32(uint64_t(mesh), &nv) || !a.u32(uint64_t(mesh) + 4, &voff) || !a.u32(uint64_t(mesh) + 0xC, &goff) || !a.u32(uint64_t(mesh) + 0x44, &nidx) ||
        !a.u32(uint64_t(mesh) + 0x48, &ioff) || !a.u32(uint64_t(mesh) + 0x60, &vfmt))
        return fail(err, "%s: mesh %X outside the actor", actor, mesh);
    const uint32_t stride = vertex_stride(vfmt);
    if (!stride) return fail(err, "%s: vertex format %08X is not one the mod draws", actor, vfmt);
    if (nv < 3 || nv > 65535) return fail(err, "%s: %u vertices", actor, nv);
    if (nidx < 3 || nidx % 3 || nidx > (1u << 20)) return fail(err, "%s: %u indices", actor, nidx);
    if (!a.has(voff, uint64_t(nv) * stride)) return fail(err, "%s: %u vertices at %X run past the actor (%X bytes)", actor, nv, voff, r.size);
    if (!a.has(ioff, uint64_t(nidx) * 2)) return fail(err, "%s: %u indices at %X run past the actor (%X bytes)", actor, nidx, ioff, r.size);
    m->nv = nv, m->stride = stride, m->nidx = nidx;
    m->vertices.assign(a.p + voff, a.p + voff + size_t(nv) * stride);
    m->indices.resize(nidx);
    for (uint32_t i = 0; i < nidx; ++i) {
        uint32_t ix = 0;
        a.u16(uint64_t(ioff) + 2ull * i, &ix);
        if (ix >= nv) return fail(err, "%s: index %u is %u, past its %u vertices", actor, i, ix, nv);
        m->indices[i] = uint16_t(ix);
    }
    // The first primitive group's textures: diffuse, normal map, specular.
    uint32_t ngroups = 0, tl = 0, nt = 0;
    if (!a.u32(goff, &ngroups) || !a.u32(uint64_t(goff) + 8, &tl) || !ngroups) return fail(err, "%s: primitive groups at %X unreadable", actor, goff);
    if (tl < 4 || !a.u32(uint64_t(tl) - 4, &nt) || nt > 16 || !a.has(tl, 4ull * nt)) return fail(err, "%s: texture list at %X unreadable", actor, tl);
    for (uint32_t k = 0; k < nt && k < 3; ++k) {
        uint32_t h = 0;
        a.u32(uint64_t(tl) + 4ull * k, &h);
        int found = -1;
        for (size_t i = 0; i < gun->textures.size(); ++i)
            if (gun->textures[i].hash == h) found = int(i);
        if (found < 0) {
            const Row* tr = find_row(rows, kTEXR, h);
            if (!tr) return fail(err, "%s: texture %08X not in the pack", actor, h);
            PackTexture t;
            if (!read_texture(img, *tr, &t, err)) return false;
            const uint64_t names = (rows.size() * 20 + 15) & ~uint64_t(15);
            img.cstr(names + tr->noff, &t.name);
            gun->textures.push_back(std::move(t));
            found = int(gun->textures.size() - 1);
        }
        m->tex[k] = found;
    }
    return true;
}

}  // namespace

bool pack_inflate(const uint8_t* file, size_t size, std::vector<uint8_t>* image, std::string* err) {
    const View f{file, size};
    uint32_t comp = 0, full = 0;
    if (!file || !f.u32(0x140, &comp) || !f.u32(0x144, &full) || size < kPackHeader + 2) return fail(err, "file of %zu bytes: no pack header", size);
    if (!f.has(kPackHeader, comp)) return fail(err, "header says %u compressed bytes, the file has %zu after its header", comp, size - kPackHeader);
    if (!full || full > kPackMaxImage) return fail(err, "header says %u bytes inflated", full);
    const uint8_t cmf = file[kPackHeader], flg = file[kPackHeader + 1];
    if ((cmf & 0x0F) != 8 || ((cmf << 8) | flg) % 31) return fail(err, "no zlib stream after the header (%02X %02X)", cmf, flg);
    image->assign(full, 0);
    const size_t got = tinfl_decompress_mem_to_mem(image->data(), image->size(), file + kPackHeader, comp, TINFL_FLAG_PARSE_ZLIB_HEADER);
    if (got == TINFL_DECOMPRESS_MEM_TO_MEM_FAILED) {
        image->clear();
        return fail(err, "the zlib stream does not inflate to %u bytes (corrupt, or longer)", full);
    }
    if (got != full) {
        image->clear();
        return fail(err, "inflated to %zu bytes, the header says %u", got, full);
    }
    return true;
}

bool pack_read_gun(const std::vector<uint8_t>& image, const char* actor, PackGun* out, std::string* err) {
    *out = PackGun{};
    const View v{image.data(), image.size()};
    std::vector<Row> rows;
    if (!read_table(v, &rows, err)) return false;
    out->resources = rows.size();
    const Row* g = find_row(rows, kACTR, bt_hash(actor));
    if (!g) return fail(err, "no actor %s in the pack (%zu resources)", actor, rows.size());
    if (!read_mesh(v, rows, *g, actor, out, &out->gun, err)) return false;
    const std::string clip = std::string(actor) + "_Clip";
    if (const Row* c = find_row(rows, kACTR, bt_hash(clip.c_str()))) {
        if (!read_mesh(v, rows, *c, clip.c_str(), out, &out->clip, err)) return false;
        out->has_clip = true;
    }
    return true;
}

}  // namespace hv::vr
