// REQ-319
// The glass before tall halls: which parts of a building are one, and the panes
// on their walls. See HallGlass.hpp.

#include <cstddef>
#include <vector>

#include "BuildingKitInternal.hpp"

namespace mechapunk::kit {

HallPicture Builder::HallOf(const Mass& mass) const {
    switch (p_.style) {
        case LabStyle::CityHall:
            return mass.kind == MassKind::Hall && mass.firstFloor == 0 ? HallPicture::CityHall : HallPicture::None;
        case LabStyle::Mall: return mass.kind == MassKind::Glass ? HallPicture::Mall : HallPicture::None;
        case LabStyle::Cinema: return mass.kind == MassKind::Glass ? HallPicture::Cinema : HallPicture::None;
        case LabStyle::Theater: return mass.kind == MassKind::Block ? HallPicture::Theater : HallPicture::None;
        default: return HallPicture::None;
    }
}

// One pane from end to end behind the bars, cut only between two doors: each
// pane that sees another part of the hall is a material of its own.
void Builder::HallPanes(const Edge& edge, const Opening& opening, float s0, float s1, float y0, float y1, float recess) {
    const Mass& mass = MassOf(edge.mass);
    // A side wall looks at the middle of the same hall, not at a squeezed one.
    const HallBox hall{.picture = HallOf(mass),
                       .middle = static_cast<float>(edge.alongX ? mass.x0 + mass.x1 : edge.a0 + edge.a1) * 0.5F,
                       .foot = Base(mass.firstFloor) + p_.slabThickness,
                       .width = static_cast<float>(mass.x1 - mass.x0),
                       .height = Base(mass.endFloor) - Base(mass.firstFloor) - p_.slabThickness};
    const std::vector<float> cuts = PaneCuts(opening, s0, s1, 1);
    for (std::size_t index = 1; index < cuts.size(); ++index) {
        AddAlong(edge, cuts[index - 1], cuts[index], y0, y1, -recess - 0.03F, -recess, PieceKind::Glass);
        pieces_.back().hall = hall;
        pieces_.back().outward = edge.out > 0.0F ? 1 : -1;
        MarkDoorway(opening, cuts[index - 1], cuts[index]);
    }
}

}  // namespace mechapunk::kit
