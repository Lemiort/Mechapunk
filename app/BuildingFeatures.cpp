// The building lab's features beyond the storeys: roof gear, crowns,
// spires, signs, canopies, porticos, helipads, and the docks, chimneys,
// tanks and pipe racks of the industrial styles. See BuildingKit.hpp.

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <utility>
#include <vector>

#include "BuildingKitInternal.hpp"

namespace mechapunk::kit {

void Builder::RoofGear(const Mass& mass, std::uint32_t salt) {
    const float top = RoofOf(mass);
    const auto x0 = static_cast<float>(mass.x0);
    const auto x1 = static_cast<float>(mass.x1);
    const auto z0 = static_cast<float>(mass.z0);
    const auto z1 = static_cast<float>(mass.z1);
    const float cx = (x0 + x1) * 0.5F;
    const float cz = (z0 + z1) * 0.5F;
    // The machine room over the lifts, with its own roof slab.
    const float hw = std::min(4.0F, (x1 - x0) * 0.25F);
    const float hd = std::min(3.0F, (z1 - z0) * 0.25F);
    Add({cx - hw, top, cz - hd}, {cx + hw, top + 3.0F, cz + hd}, PieceKind::Roof);
    Add({cx - hw - 0.2F, top + 3.0F, cz - hd - 0.2F}, {cx + hw + 0.2F, top + 3.2F, cz + hd + 0.2F}, PieceKind::Slab);
    if (!p_.roofGear) {
        return;
    }
    const auto spot = [&](std::uint32_t key) {
        const float u = static_cast<float>(Hash(p_.seed, salt + key) % 100) / 100.0F;
        const float v = static_cast<float>(Hash(p_.seed, salt + key + 40) % 100) / 100.0F;
        return std::pair{x0 + 1.5F + (u * std::max(0.0F, x1 - x0 - 3.0F)), z0 + 1.5F + (v * std::max(0.0F, z1 - z0 - 3.0F))};
    };
    const auto [tx, tz] = spot(1);
    for (const float dx : {-0.8F, 0.8F}) {
        for (const float dz : {-0.8F, 0.8F}) {
            Add({tx + dx - 0.08F, top, tz + dz - 0.08F}, {tx + dx + 0.08F, top + 1.2F, tz + dz + 0.08F}, PieceKind::Frame);
        }
    }
    Add({tx - 1.1F, top + 1.2F, tz - 1.1F}, {tx + 1.1F, top + 3.2F, tz + 1.1F}, PieceKind::Roof);
    const std::uint32_t vents = 2 + (Hash(p_.seed, salt + 2) % 3);
    for (std::uint32_t vent = 0; vent < vents; ++vent) {
        const auto [vx, vz] = spot(10 + vent);
        const float h = 0.8F + (0.4F * static_cast<float>(Hash(p_.seed, salt + 20 + vent) % 3));
        Add({vx - 0.4F, top, vz - 0.4F}, {vx + 0.4F, top + h, vz + 0.4F}, PieceKind::Roof);
        Add({vx - 0.5F, top + h, vz - 0.5F}, {vx + 0.5F, top + h + 0.1F, vz + 0.5F}, PieceKind::Frame);
    }
    Add({cx - 0.06F, top + 3.2F, cz - 0.06F}, {cx + 0.06F, top + 8.0F, cz + 0.06F}, PieceKind::Frame);
    Add({cx - 0.15F, top + 8.0F, cz - 0.15F}, {cx + 0.15F, top + 8.3F, cz + 0.15F}, PieceKind::Beacon);
}

// Loading docks on the street face of a hall: doors with dock levellers
// and a canopy over them.
void Builder::Docks(const Mass& hall, float x0, float x1) {
    const auto face = static_cast<float>(hall.z1);
    for (float x = x0; x + 4.0F <= x1; x += 5.0F) {
        Add({x, 1.2F, face}, {x + 3.5F, 5.0F, face + 0.06F}, PieceKind::Spandrel);
        Add({x - 0.1F, 5.0F, face}, {x + 3.6F, 5.25F, face + 0.12F}, PieceKind::Frame);
        Add({x, 0.0F, face}, {x + 3.5F, 1.2F, face + 2.5F}, PieceKind::Slab);
        Add({x + 0.3F, 0.0F, face + 2.5F}, {x + 0.6F, 1.0F, face + 2.6F}, PieceKind::Rail);
        Add({x + 2.9F, 0.0F, face + 2.5F}, {x + 3.2F, 1.0F, face + 2.6F}, PieceKind::Rail);
    }
    Add({x0 - 0.5F, 5.6F, face}, {x1 + 0.5F, 5.85F, face + 4.0F}, PieceKind::Roof);
}

void Builder::Chimney(float x, float z, float half, float height) {
    Add({x - half, 0.0F, z - half}, {x + half, height, z + half}, PieceKind::Wall);
    for (float y = 8.0F; y < height - 2.0F; y += 8.0F) {
        Add({x - half - 0.1F, y, z - half - 0.1F}, {x + half + 0.1F, y + 0.4F, z + half + 0.1F}, PieceKind::Frame);
    }
    Add({x - half - 0.15F, height, z - half - 0.15F}, {x + half + 0.15F, height + 0.6F, z + half + 0.15F},
        PieceKind::Frame);
    Add({x - 0.2F, height + 0.6F, z - half - 0.1F}, {x + 0.2F, height + 0.9F, z - half + 0.3F}, PieceKind::Beacon);
}

// A round tank as an octagon of three boxes, with a ladder and a rim.
void Builder::Tank(float x, float z, float radius, float height) {
    const float side = radius * 0.414F;
    Add({x - radius, 0.0F, z - side}, {x + radius, height, z + side}, PieceKind::Wall);
    Add({x - side, 0.0F, z - radius}, {x + side, height, z + radius}, PieceKind::Wall);
    const float diagonal = radius * 0.71F;
    Add({x - diagonal, 0.0F, z - diagonal}, {x + diagonal, height, z + diagonal}, PieceKind::Wall);
    Add({x - diagonal, height, z - diagonal}, {x + diagonal, height + 0.6F, z + diagonal}, PieceKind::Roof);
    Add({x - 0.3F, 0.0F, z + radius}, {x + 0.3F, height + 1.0F, z + radius + 0.15F}, PieceKind::Rail);
    for (float y = 3.0F; y < height; y += 3.0F) {
        Add({x - radius - 0.05F, y, z - side}, {x + radius + 0.05F, y + 0.15F, z + side}, PieceKind::Frame);
    }
}

void Builder::BuildWarehouse() {
    const Mass& office = masses_.front();
    const Mass& hall = masses_.back();
    const float top = RoofOf(hall);
    const auto w = static_cast<float>(p_.lotWidth);
    const auto d = static_cast<float>(p_.lotDepth);
    // The yard: paving, a fence along the street with a gate, and docks.
    Add({0.0F, 0.0F, static_cast<float>(hall.z1)}, {w, 0.06F, d}, PieceKind::Slab);
    Add({0.0F, 0.0F, d - 0.15F}, {w * 0.6F, 2.0F, d}, PieceKind::Rail);
    Add({w * 0.6F + 10.0F, 0.0F, d - 0.15F}, {w, 2.0F, d}, PieceKind::Rail);
    Docks(hall, static_cast<float>(office.x1) + 3.0F, w - 2.0F);
    // Roof lights and vents in rows.
    for (float x = 6.0F; x < w - 6.0F; x += 12.0F) {
        Add({x, top, 6.0F}, {x + 1.2F, top + 0.4F, static_cast<float>(hall.z1) - 6.0F}, PieceKind::Glass);
        Add({x + 6.0F, top, 10.0F}, {x + 7.2F, top + 1.4F, 11.2F}, PieceKind::Roof);
    }
    Add({4.0F, fhTop(office), static_cast<float>(office.z0) + 1.0F},
        {12.0F, fhTop(office) + 1.0F, static_cast<float>(office.z0) + 1.3F}, PieceKind::Sign);
}

void Builder::BuildFactory() {
    const Mass& office = masses_.front();
    const Mass& hall = masses_.back();
    const float top = RoofOf(hall);
    const auto w = static_cast<float>(p_.lotWidth);
    const auto z1 = static_cast<float>(hall.z1);
    // A sawtooth roof: glazed north lights facing the back, each tooth a
    // step that falls toward the next.
    for (float z = 2.0F; z + 8.0F <= z1 - 1.0F; z += 8.0F) {
        Add({1.0F, top, z}, {w - 1.0F, top + 2.4F, z + 0.15F}, PieceKind::Glass);
        Add({1.0F, top + 2.4F, z}, {w - 1.0F, top + 2.6F, z + 3.0F}, PieceKind::Roof);
        Add({1.0F, top + 1.6F, z + 3.0F}, {w - 1.0F, top + 1.8F, z + 5.5F}, PieceKind::Roof);
        Add({1.0F, top + 0.8F, z + 5.5F}, {w - 1.0F, top + 1.0F, z + 8.0F}, PieceKind::Roof);
        Add({1.0F, top, z + 0.15F}, {w - 1.0F, top + 0.8F, z + 8.0F}, PieceKind::Wall);
    }
    Chimney(w - 5.0F, 4.0F, 1.2F, 32.0F);
    Docks(hall, static_cast<float>(office.x1) + 3.0F, w - 2.0F);
    Add({2.0F, fhTop(office) - 1.0F, static_cast<float>(office.z1) + 0.05F},
        {static_cast<float>(office.x1) - 2.0F, fhTop(office) - 0.2F, static_cast<float>(office.z1) + 0.3F},
        PieceKind::Sign);
}

void Builder::BuildPlant() {
    const Mass& control = masses_.front();
    const Mass& hall = masses_.back();
    const auto w = static_cast<float>(p_.lotWidth);
    const auto d = static_cast<float>(p_.lotDepth);
    const float hallTop = RoofOf(hall);
    RoofGear(control, 7);
    // Two stacks behind the turbine hall.
    Chimney(static_cast<float>(hall.x1) * 0.3F, 2.0F, 1.5F, 55.0F);
    Chimney(static_cast<float>(hall.x1) * 0.7F, 2.0F, 1.5F, 55.0F);
    // Tanks in the east of the lot, in a row.
    const float east = static_cast<float>(hall.x1) + 4.0F;
    const float radius = std::min(6.0F, (w - east - 4.0F) / 4.0F);
    float z = 4.0F + radius;
    for (int tank = 0; tank < 3 && z + radius < d - 16.0F; ++tank, z += (2.0F * radius) + 3.0F) {
        Tank(w - 2.0F - radius, z, radius, 10.0F + (2.0F * static_cast<float>(tank % 2)));
    }
    // A pipe rack from the hall to the tanks.
    const float rackZ = static_cast<float>(hall.z1) - 6.0F;
    for (float x = static_cast<float>(hall.x1); x < w - 2.0F; x += 6.0F) {
        Add({x, 0.0F, rackZ - 0.15F}, {x + 0.3F, 6.0F, rackZ + 0.15F}, PieceKind::Frame);
        Add({x, 0.0F, rackZ + 2.85F}, {x + 0.3F, 6.0F, rackZ + 3.15F}, PieceKind::Frame);
    }
    for (int pipe = 0; pipe < 3; ++pipe) {
        const float pz = rackZ + 0.4F + (static_cast<float>(pipe) * 0.9F);
        Add({static_cast<float>(hall.x1), 6.0F, pz}, {w - 2.0F, 6.6F, pz + 0.6F}, PieceKind::Rail);
    }
    // Transformers behind a fence by the control block.
    const float yx = static_cast<float>(control.x1) + 4.0F;
    for (float x = yx; x + 3.0F < w - 4.0F && x < yx + 20.0F; x += 6.0F) {
        Add({x, 0.0F, d - 12.0F}, {x + 3.0F, 3.5F, d - 9.0F}, PieceKind::Roof);
        Add({x + 0.5F, 3.5F, d - 11.5F}, {x + 2.5F, 5.0F, d - 11.2F}, PieceKind::Frame);
    }
    Add({yx - 1.0F, 0.0F, d - 4.0F}, {std::min(yx + 22.0F, w - 2.0F), 2.4F, d - 3.9F}, PieceKind::Rail);
    // Cooling fans on the hall's roof.
    for (float x = 4.0F; x + 4.0F < static_cast<float>(hall.x1); x += 6.0F) {
        Add({x, hallTop, 8.0F}, {x + 4.0F, hallTop + 1.5F, 12.0F}, PieceKind::Roof);
        Add({x + 0.5F, hallTop + 1.5F, 8.5F}, {x + 3.5F, hallTop + 1.6F, 11.5F}, PieceKind::Spandrel);
    }
}

void Builder::Crown(const Mass& mass) {
    const float top = RoofOf(mass);
    const float h = p_.crownHeight;
    if (h <= 0.1F) {
        return;
    }
    const auto x0 = static_cast<float>(mass.x0);
    const auto x1 = static_cast<float>(mass.x1);
    const auto z0 = static_cast<float>(mass.z0);
    const auto z1 = static_cast<float>(mass.z1);
    for (float x = x0; x <= x1 + 0.01F; x += 1.2F) {
        for (const float z : {z0, z1}) {
            Add({x - 0.08F, top, z - 0.35F}, {x + 0.08F, top + h, z + 0.35F}, PieceKind::Fin);
        }
    }
    for (float z = z0; z <= z1 + 0.01F; z += 1.2F) {
        for (const float x : {x0, x1}) {
            Add({x - 0.35F, top, z - 0.08F}, {x + 0.35F, top + h, z + 0.08F}, PieceKind::Fin);
        }
    }
    Add({x0 - 0.35F, top + h - 0.3F, z0 - 0.35F}, {x1 + 0.35F, top + h, z0 + 0.35F}, PieceKind::Fin);
    Add({x0 - 0.35F, top + h - 0.3F, z1 - 0.35F}, {x1 + 0.35F, top + h, z1 + 0.35F}, PieceKind::Fin);
    Add({x0 - 0.35F, top + h - 0.3F, z0 - 0.35F}, {x0 + 0.35F, top + h, z1 + 0.35F}, PieceKind::Fin);
    Add({x1 - 0.35F, top + h - 0.3F, z0 - 0.35F}, {x1 + 0.35F, top + h, z1 + 0.35F}, PieceKind::Fin);
}

void Builder::Features() {
    if (masses_.empty()) {
        return;
    }
    floor_ = top_ - 1;
    const auto w = static_cast<float>(p_.lotWidth);
    const auto d = static_cast<float>(p_.lotDepth);
    const float fh = p_.floorHeight;
    // The tops of the masses nothing stands on.
    std::vector<const Mass*> tops;
    for (const Mass& mass : masses_) {
        const Floorplate above = PlateAt(mass.endFloor);
        const int cx = (mass.x0 + mass.x1) / 2;
        const int cz = (mass.z0 + mass.z1) / 2;
        if (above.At(cx, cz) < 0 && mass.kind != MassKind::Open) {
            tops.push_back(&mass);
        }
    }
    const Mass* highest = nullptr;
    for (const Mass* mass : tops) {
        if (highest == nullptr || mass->endFloor > highest->endFloor) {
            highest = mass;
        }
    }
    using enum LabStyle;
    switch (p_.style) {
        case Shed: {
            // Monitor roof lights along the hall.
            const float top = RoofOf(masses_.front());
            for (float x = 4.0F; x + 5.0F < w - 2.0F; x += 7.5F) {
                Add({x, top, 3.0F}, {x + 0.2F, top + 1.6F, d - 3.0F}, PieceKind::Wall);
                Add({x + 4.8F, top, 3.0F}, {x + 5.0F, top + 1.6F, d - 3.0F}, PieceKind::Wall);
                Add({x + 0.2F, top + 0.2F, 3.0F}, {x + 4.8F, top + 1.4F, 3.05F}, PieceKind::Glass);
                Add({x + 0.2F, top + 0.2F, d - 3.05F}, {x + 4.8F, top + 1.4F, d - 3.0F}, PieceKind::Glass);
                Add({x - 0.2F, top + 1.6F, 2.7F}, {x + 5.2F, top + 1.85F, d - 2.7F}, PieceKind::Roof);
            }
            return;
        }
        case ParkingGarage:
            for (float x = 4.0F; x < w - 2.0F; x += 10.0F) {
                for (float z = 4.0F; z < d - 2.0F; z += 10.0F) {
                    const float top = Base(top_) - p_.floorHeight + p_.slabThickness;
                    Add({x - 0.08F, top, z - 0.08F}, {x + 0.08F, top + 5.0F, z + 0.08F}, PieceKind::Frame);
                    Add({x - 0.4F, top + 5.0F, z - 0.15F}, {x + 0.4F, top + 5.15F, z + 0.15F}, PieceKind::Sign);
                }
            }
            return;
        case Warehouse:
            BuildWarehouse();
            return;
        case Factory:
            BuildFactory();
            return;
        case Plant:
            BuildPlant();
            return;
        case MiniMarket: {
            // A canopy over the shopfront and a lit sign band above it.
            Add({0.0F, 3.0F, d}, {w, 3.25F, d + 2.5F}, PieceKind::Roof);
            Add({w * 0.1F, 3.3F, d + 0.05F}, {w * 0.9F, 4.0F, d + 0.25F}, PieceKind::Sign);
            for (std::uint32_t unit = 0; unit < 2; ++unit) {
                const float x = 2.0F + (static_cast<float>(unit) * 3.0F);
                const float top = Base(top_) + p_.slabThickness;
                Add({x, top, 2.0F}, {x + 1.6F, top + 1.0F, 3.2F}, PieceKind::Roof);
            }
            return;
        }
        default:
            break;
    }
    for (const Mass* mass : tops) {
        if (mass->kind == MassKind::Hall || mass->kind == MassKind::Glass) {
            continue;
        }
        const bool tower = mass->firstFloor > 0 && (p_.style == Skyscraper || p_.style == PointTower ||
                                                    p_.style == TwinTowers || p_.style == OfficeTower);
        if (mass == highest || tower) {
            RoofGear(*mass, static_cast<std::uint32_t>(mass - masses_.data()) * 100U);
        }
        if (tower) {
            Crown(*mass);
        }
    }
    switch (p_.style) {
        case Skyscraper: {
            const float top = RoofOf(*highest) + 3.2F;
            const float cx = (static_cast<float>(highest->x0 + highest->x1)) * 0.5F;
            const float cz = (static_cast<float>(highest->z0 + highest->z1)) * 0.5F;
            for (float level = 0.0F; level < p_.spireHeight; level += 4.0F) {
                const float half = 0.6F * (1.0F - (level / (p_.spireHeight * 1.2F)));
                Add({cx - half, top + level, cz - half}, {cx + half, top + level + 4.0F, cz + half}, PieceKind::Fin);
            }
            Add({cx - 0.3F, top + p_.spireHeight, cz - 0.3F}, {cx + 0.3F, top + p_.spireHeight + 0.6F, cz + 0.3F},
                PieceKind::Beacon);
            break;
        }
        case Hospital: {
            // A helipad on the central bar, and a lit cross on the street wing.
            const Mass& bar = masses_.back();
            const float top = RoofOf(bar);
            const float cx = static_cast<float>(bar.x0 + bar.x1) * 0.5F;
            const float cz = static_cast<float>(bar.z0 + bar.z1) * 0.5F;
            Add({cx - 6.0F, top + 1.2F, cz - 6.0F}, {cx + 6.0F, top + 1.5F, cz + 6.0F}, PieceKind::Slab);
            for (const float dx : {-5.0F, 5.0F}) {
                for (const float dz : {-5.0F, 5.0F}) {
                    Add({cx + dx - 0.2F, top, cz + dz - 0.2F}, {cx + dx + 0.2F, top + 1.2F, cz + dz + 0.2F},
                        PieceKind::Frame);
                    Add({cx + dx - 0.15F, top + 1.5F, cz + dz - 0.15F}, {cx + dx + 0.15F, top + 1.7F, cz + dz + 0.15F},
                        PieceKind::Beacon);
                }
            }
            Add({cx - 2.5F, top + 1.5F, cz - 0.4F}, {cx + 2.5F, top + 1.55F, cz + 0.4F}, PieceKind::Frame);
            Add({cx - 2.5F, top + 1.5F, cz - 3.0F}, {cx - 1.7F, top + 1.55F, cz + 3.0F}, PieceKind::Frame);
            Add({cx + 1.7F, top + 1.5F, cz - 3.0F}, {cx + 2.5F, top + 1.55F, cz + 3.0F}, PieceKind::Frame);
            const float sy = Base(2) + 1.0F;
            const float sx = static_cast<float>(p_.wingWidth) * 0.5F;
            Add({sx - 2.0F, sy - 0.5F, d + 0.05F}, {sx + 2.0F, sy + 0.5F, d + 0.3F}, PieceKind::Sign);
            Add({sx - 0.5F, sy - 2.0F, d + 0.05F}, {sx + 0.5F, sy + 2.0F, d + 0.3F}, PieceKind::Sign);
            break;
        }
        case Mall: {
            // The name over the atrium.
            const Mass& atrium = masses_.front();
            const float y = Base(atrium.endFloor) - 2.5F;
            Add({static_cast<float>(atrium.x0) + 1.0F, y, d + 0.05F},
                {static_cast<float>(atrium.x1) - 1.0F, y + 1.8F, d + 0.35F}, PieceKind::Sign);
            break;
        }
        case Cinema: {
            // A marquee over the lobby doors and a tall sign on the hall's front.
            Add({w * 0.2F, fh, d}, {w * 0.8F, fh + 0.5F, d + 4.0F}, PieceKind::Roof);
            Add({w * 0.2F, fh + 0.5F, d + 3.8F}, {w * 0.8F, fh + 1.4F, d + 4.05F}, PieceKind::Sign);
            const float hallFront = d - 8.0F;
            Add({w * 0.3F, Base(2) + 1.5F, hallFront + 0.05F}, {w * 0.7F, Base(2) + 6.0F, hallFront + 0.3F},
                PieceKind::Sign);
            break;
        }
        case Theater: {
            // A portico of columns before the lobby, under a deep entablature.
            const float top = Base(2);
            const float front = d - 0.8F;
            const float count = std::max(4.0F, std::floor((w - 4.0F) / 3.5F));
            for (float index = 0.0F; index <= count; index += 1.0F) {
                const float x = 2.0F + (index * (w - 4.0F) / count);
                Add({x - 0.4F, 0.0F, front - 0.4F}, {x + 0.4F, top, front + 0.4F}, PieceKind::Wall);
            }
            Add({0.0F, top, d - 3.0F}, {w, top + 1.2F, d}, PieceKind::Wall);
            Add({0.0F, top + 1.2F, d - 3.0F}, {w, top + 1.5F, d + 0.2F}, PieceKind::Frame);
            Add({w * 0.25F, top - 1.6F, d - 3.0F}, {w * 0.75F, top - 0.6F, d - 2.95F}, PieceKind::Sign);
            break;
        }
        case PoliceStation: {
            Add({w * 0.35F, fh - 0.6F, d + 0.05F}, {w * 0.65F, fh - 0.1F, d + 0.3F}, PieceKind::Sign);
            const float top = RoofOf(masses_.front());
            Add({2.0F, top, 2.0F}, {2.4F, top + 14.0F, 2.4F}, PieceKind::Frame);
            Add({1.9F, top + 14.0F, 1.9F}, {2.5F, top + 14.4F, 2.5F}, PieceKind::Beacon);
            break;
        }
        default:
            break;
    }
}

}  // namespace mechapunk::kit
