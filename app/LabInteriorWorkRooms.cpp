// The furniture of the lab's workplaces and venues (LabInterior.hpp), laid
// out with the placer of LabFurnish.hpp: pods of desks, aisles of shelves,
// rows of beds, racking, machines, and seats rising from a screen or a
// stage. Pieces go on grids over the room, each only where it fits, with
// ways left along every side that is not an outside wall.

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

#include "LabFurnish.hpp"

namespace mechapunk::furnish {

// Rows of seats facing -v, each a step higher than the one before, from
// `first` back to the room's end; blocks of at most three rows of six
// seats, an aisle between them and down each side.
void Seats(Unit& unit, float first, float rake) {
    const LabRect& r = unit.Room();
    constexpr float kRow = 1.05F;
    constexpr float kSeats = 3.35F;
    constexpr float kAisle = 1.2F;
    // Seats a row holds, from the left: a block of up to three, then an aisle.
    std::vector<float> places;
    float width = 0.0F;
    while (width + kSeats <= r.Width() - (2.0F * 1.3F)) {
        if (!places.empty() && places.size() % 3 == 0) {
            if (width + kAisle + kSeats > r.Width() - (2.0F * 1.3F)) {
                break;
            }
            width += kAisle;
        }
        places.push_back(width + (kSeats * 0.5F));
        width += kSeats;
    }
    if (places.empty()) {
        return;
    }
    const float u0 = ((r.x0 + r.x1) * 0.5F) - (width * 0.5F);
    int row = 0;
    for (float v = r.z0 + first; v + kRow < r.z1 - 1.2F; v += kRow, ++row) {
        const float lift = rake * static_cast<float>(row);
        if (lift > 0.0F) {
            unit.Block(u0, u0 + width, v - 0.35F, v + 0.7F, 0.0F, lift, PieceKind::Slab);
        }
        for (const float place : places) {
            unit.Place(Ornament::SeatRow, u0 + place, v + 0.1F, Face::Door, 0.0F, lift);
        }
    }
}

namespace {

// Calls `put(u, v)` at the middles of a grid of cells `spanU` by `spanV`,
// `pitchU` and `pitchV` apart, centred in the room.
template <typename Put>
void Grid(const LabRect& r, float spanU, float spanV, float pitchU, float pitchV, Put put) {
    const auto count = [](float length, float span, float pitch) {
        return length < span ? 0 : static_cast<int>(std::floor((length - span) / pitch)) + 1;
    };
    const int nu = count(r.Width() - 1.6F, spanU, pitchU);
    const int nv = count(r.Depth() - 1.6F, spanV, pitchV);
    const float u0 = r.x0 + ((r.Width() - (static_cast<float>(nu - 1) * pitchU)) * 0.5F);
    const float v0 = r.z0 + ((r.Depth() - (static_cast<float>(nv - 1) * pitchV)) * 0.5F);
    for (int iv = 0; iv < nv; ++iv) {
        for (int iu = 0; iu < nu; ++iu) {
            put(u0 + (static_cast<float>(iu) * pitchU), v0 + (static_cast<float>(iv) * pitchV), iu, iv);
        }
    }
}

// A strip too narrow for pods: desks in a line along its windows. REQ-317
void DeskLine(Unit& unit) {
    const LabRect& r = unit.Room();
    const std::uint8_t facade = unit.Lab().facade;
    constexpr float kPitch = 1.5F;
    const bool alongV = r.Depth() > r.Width();
    const float length = (alongV ? r.Depth() : r.Width()) - 1.0F;
    const int count = static_cast<int>(length / kPitch);
    const bool low = (facade & (alongV ? 1U : 4U)) != 0;
    // Off the way kept along a side without windows.
    const float off = (facade & (alongV ? 3U : 12U)) != 0 ? 0.0F : 0.8F;
    const Face desk = alongV ? (low ? Face::East : Face::West) : (low ? Face::Window : Face::Door);
    const Face chair = alongV ? (low ? Face::West : Face::East) : (low ? Face::Door : Face::Window);
    for (int index = 0; index < count; ++index) {
        const float along = 0.5F + (length * (static_cast<float>(index) + 0.5F) / static_cast<float>(count));
        const auto put = [&](Ornament piece, float in, Face face) {
            const float across = low ? in : (alongV ? r.Width() : r.Depth()) - in;
            return unit.Place(piece, r.x0 + (alongV ? across : along), r.z0 + (alongV ? along : across), face);
        };
        if (put(Ornament::Desk, off + 0.5F, desk)) {
            put(Ornament::Chair, off + 1.13F, chair);
        }
    }
}

// Pods of four desks, two facing two, a chair at each.
void Office(Unit& unit) {
    SupplyShelf(unit);
    if (std::min(unit.Room().Width(), unit.Room().Depth()) < 4.5F) {
        DeskLine(unit);
        return;
    }
    Grid(unit.Room(), 2.9F, 2.6F, 4.3F, 4.1F, [&](float u, float v, int, int) {
        for (const float du : {-0.72F, 0.72F}) {
            if (unit.Place(Ornament::Desk, u + du, v - 0.33F, Face::Door)) {
                unit.Place(Ornament::Chair, u + du, v - 1.0F, Face::Window);
            }
            if (unit.Place(Ornament::Desk, u + du, v + 0.33F, Face::Window)) {
                unit.Place(Ornament::Chair, u + du, v + 1.0F, Face::Door);
            }
        }
    });
    if (std::min(unit.Room().Width(), unit.Room().Depth()) < 8.5F) {
        DeskLine(unit);  // What fits by the windows.
    }
    const LabRect& r = unit.Room();
    unit.Place(Ornament::Plant, r.x0 + 1.2F, r.z0 + 1.2F, Face::Window);
    unit.Place(Ornament::Plant, r.x1 - 1.2F, r.z1 - 1.2F, Face::Door);
}

// A table for six, a screen on the far wall.
void Meeting(Unit& unit) {
    const LabRect& r = unit.Room();
    const float u = (r.x0 + r.x1) * 0.5F;
    const float v = (r.z0 + r.z1) * 0.5F + 0.2F;
    unit.Place(Ornament::WallScreen, u, r.z1 - 0.1F, Face::Door, 0.0F, 1.0F);
    for (const float dv : {-0.45F, 0.45F}) {
        unit.Place(Ornament::Table, u, v + dv, Face::East);
    }
    for (const float dv : {-0.75F, 0.0F, 0.75F}) {
        unit.Place(Ornament::Chair, u - 0.75F, v + dv, Face::East);
        unit.Place(Ornament::Chair, u + 0.75F, v + dv, Face::West);
    }
}

// Tills by the street door, then gondolas of shelves back to back.
void Market(Unit& unit) {
    const LabRect& r = unit.Room();
    if (unit.Lab().enclosure == LabEnclosure::Boxed) {
        // A mall's anchor: tills across its open front (v from the front).
        for (float u = r.x0 + 2.5F; u + 1.5F < r.x1; u += 4.0F) {
            unit.Place(Ornament::ShopCounter, u, r.z0 + 3.0F, Face::Window);
        }
        unit.PlaceShelves();
        return;
    }
    if ((unit.Lab().facade & 8U) != 0) {
        for (float u = r.x0 + 2.5F; u + 1.5F < r.x1; u += 4.0F) {
            unit.Place(Ornament::ShopCounter, u, r.z1 - 3.0F, Face::Door);
        }
        unit.Keep(r.x0, r.x1, r.z1 - 4.2F, r.z1);
    }
    Grid(r, 7.4F, 1.0F, 9.4F, 3.3F, [&](float u, float v, int, int) {
        for (float du = -2.775F; du < 2.8F; du += 1.85F) {
            unit.Place(Ornament::ShopShelf, u + du, v - 0.26F, Face::Door);
            unit.Place(Ornament::ShopShelf, u + du, v + 0.26F, Face::Window);
        }
    });
}

// A shop's stock room has one row of shelves along its far wall: what the
// shop's own have no room for is little. Customs', a hall, has rows of them
// back to back. A storeroom that is nobody's has none.
// REQ-336 REQ-356
void Stock(Unit& unit) {
    if (!unit.Lab().storeOf) {
        return;
    }
    const LabRect& r = unit.Room();
    if (unit.Lab().enclosure == LabEnclosure::Open) {
        unit.Keep(r.x0, r.x1, r.z1 - 2.0F, r.z1);
        Grid(r, 7.4F, 1.0F, 8.9F, 2.6F, [&](float u, float v, int, int) {
            for (float du = -2.775F; du < 2.8F; du += 1.85F) {
                unit.Place(Ornament::ShopShelf, u + du, v - 0.26F, Face::Door);
                unit.Place(Ornament::ShopShelf, u + du, v + 0.26F, Face::Window);
            }
        });
        return;
    }
    for (float u = r.x0 + 1.05F; u + 0.9F < r.x1; u += 1.85F) {
        unit.Place(Ornament::ShopShelf, u, r.z1 - 0.32F, Face::Door);
    }
}

// Rows of beds, their heads together down the middle of each row.
void Ward(Unit& unit) {
    Grid(unit.Room(), 1.0F, 4.4F, 2.3F, 6.6F, [&](float u, float v, int, int) {
        unit.Place(Ornament::HospitalBed, u, v - 1.12F, Face::Door);
        unit.Place(Ornament::HospitalBed, u, v + 1.12F, Face::Window);
    });
    const LabRect& r = unit.Room();
    unit.Place(Ornament::Plant, r.x0 + 1.2F, r.z0 + 1.2F, Face::Window);
}

// A bed with its head on the far wall, a basin, a doctor's desk by the door.
void Treatment(Unit& unit) {
    const LabRect& r = unit.Room();
    unit.Place(Ornament::HospitalBed, (r.x0 + r.x1) * 0.5F + 0.4F, r.z1 - 1.15F, Face::Door);
    unit.Place(Ornament::Washbasin, r.x1 - 0.32F, r.z0 + 1.6F, Face::West);
    if (unit.Place(Ornament::Desk, r.x0 + 0.4F, r.z0 + 2.1F, Face::East)) {
        unit.Place(Ornament::Chair, r.x0 + 1.05F, r.z0 + 2.1F, Face::West);
    }
}

// A bunk along a side wall, a toilet in the far corner.
void Cell(Unit& unit) {
    const LabRect& r = unit.Room();
    unit.Place(Ornament::BedSingle, r.x1 - 0.55F, r.z1 - 1.15F, Face::Door);
    unit.Place(Ornament::Toilet, r.x0 + 0.4F, r.z1 - 0.42F, Face::Door);
}

void Plant(Unit& unit) {
    Grid(unit.Room(), 1.9F, 1.4F, 3.2F, 3.4F, [&](float u, float v, int, int iv) {
        unit.Place(Ornament::Machine, u, v, iv % 2 == 0 ? Face::Window : Face::Door);
    });
}

// Benches in rows, a machine at the end of each; the street side clear for the doors.
void Workshop(Unit& unit) {
    const LabRect& r = unit.Room();
    unit.Keep(r.x0, r.x1, r.z1 - 4.0F, r.z1);
    Grid(r, 2.0F, 2.0F, 3.0F, 4.0F, [&](float u, float v, int iu, int) {
        unit.Place(iu % 3 == 2 ? Ornament::Machine : Ornament::Workbench, u, v, Face::Window);
    });
}

// Lines of machines, a bench between every few.
void Production(Unit& unit) {
    const LabRect& r = unit.Room();
    unit.Keep(r.x0, r.x1, r.z1 - 4.0F, r.z1);
    Grid(r, 1.9F, 1.4F, 2.4F, 4.6F, [&](float u, float v, int iu, int iv) {
        unit.Place(iu % 4 == 3 ? Ornament::Workbench : Ornament::Machine, u, v, iv % 2 == 0 ? Face::Window : Face::Door);
    });
}

// Racking back to back with a forklift's aisle between; the loading side clear.
void Racks(Unit& unit) {
    const LabRect& r = unit.Room();
    unit.Keep(r.x0, r.x1, r.z1 - 6.0F, r.z1);
    Grid(r, 2.7F, 2.2F, 2.72F, 5.4F, [&](float u, float v, int iu, int) {
        if (iu % 10 == 9) {
            return;  // A cross aisle.
        }
        for (const bool door : {true, false}) {
            if (unit.Place(Ornament::Rack, u, door ? v - 0.55F : v + 0.55F, door ? Face::Door : Face::Window)) {
                unit.Last().paint = Paint::PanelLight;  // Steel, so that the cartons stand out.
            }
        }
    });
}

// A lit screen on the -v wall and rows of seats rising from it.
void Cinema(Unit& unit) {
    const LabRect& r = unit.Room();
    const float height = unit.Lab().height > 0.0F ? unit.Lab().height : 3.0F;
    const float inset = r.Width() * 0.1F;
    const float top = std::min(height - 0.8F, 1.6F + ((r.Width() - (2.0F * inset)) * 0.42F));
    unit.Block(r.x0 + inset, r.x1 - inset, r.z0 + 0.05F, r.z0 + 0.15F, 1.6F, top, PieceKind::Sign);
    // The back row still sits under the ceiling, however deep the room.
    const float first = std::max(5.0F, r.Width() * 0.35F);
    const float rows = std::max(1.0F, (r.Depth() - first - 1.2F) / 1.05F);
    Seats(unit, first, std::min(0.2F, (height - 2.0F) / rows));
}

void Foyer(Unit& unit) {
    const LabRect& r = unit.Room();
    if (unit.Lab().main) {
        unit.Place(Ornament::ShopCounter, (r.x0 + r.x1) * 0.5F, r.z0 + 1.8F, Face::Window);
    }
    for (float bu = r.x0 + 3.0F; bu + 1.0F < r.x1; bu += 5.0F) {
        unit.Place(Ornament::Bench, bu, (r.z0 + r.z1) * 0.5F + 1.0F, Face::Window);
    }
    unit.Place(Ornament::Plant, r.x0 + 1.2F, r.z0 + 1.2F, Face::Window);
    unit.Place(Ornament::Plant, r.x1 - 1.2F, r.z0 + 1.2F, Face::Window);
    unit.Place(Ornament::Plant, r.x0 + 1.2F, r.z1 - 1.2F, Face::Door);
    unit.Place(Ornament::Plant, r.x1 - 1.2F, r.z1 - 1.2F, Face::Door);
}

}  // namespace

void FurnishWork(Unit& unit, const LabUnit& lab) {
    switch (lab.kind) {
        case LabSpace::Office: Office(unit); break;
        case LabSpace::Meeting: Meeting(unit); break;
        case LabSpace::Market: Market(unit); break;
        case LabSpace::Stock: Stock(unit); break;
        case LabSpace::Ward: Ward(unit); break;
        case LabSpace::Treatment: Treatment(unit); break;
        case LabSpace::Cell: Cell(unit); break;
        case LabSpace::Plant: Plant(unit); break;
        case LabSpace::Workshop: Workshop(unit); break;
        case LabSpace::Production: Production(unit); break;
        case LabSpace::Racks: Racks(unit); break;
        case LabSpace::Cinema: Cinema(unit); break;
        case LabSpace::Auditorium: Seats(unit, 3.0F, 0.15F); break;
        case LabSpace::Stage: {
            const LabRect& r = unit.Room();
            unit.Block(r.x0, r.x1, r.z0, r.z1, 0.0F, 1.0F, PieceKind::Slab);
            break;
        }
        case LabSpace::Lobby:
        case LabSpace::Foyer: Foyer(unit); break;
        default: (void)(FurnishTrade(unit, lab) || FurnishCivic(unit, lab)); break;
    }
}

}  // namespace mechapunk::furnish
