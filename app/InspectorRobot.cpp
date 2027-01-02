// The robot's page in the inspector: what it is doing now, its needs and wear,
// its money, bank and landlord, its gang, its home and work with the site it
// may be building, the people it knows and what it remembers.

#include "InspectorInternal.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <format>
#include <optional>
#include <ranges>
#include <string>
#include <string_view>
#include <vector>

#include <imgui.h>

#include "BodyLists.hpp"
#include "Links.hpp"
#include "RouteLists.hpp"
#include "TrainLists.hpp"

#include "mechapunk/sim/Careers.hpp"
#include "mechapunk/sim/City.hpp"
#include "mechapunk/sim/GameTime.hpp"
#include "mechapunk/sim/Route.hpp"
#include "mechapunk/sim/Social.hpp"
#include "mechapunk/sim/Venues.hpp"
#include "UiTheme.hpp"

namespace mechapunk {

namespace {

constexpr float kNeedLabelWidth = 90.0F;
constexpr std::int32_t kLowNeed = 250;
constexpr std::int32_t kFailingWear = 750;
constexpr std::size_t kRecentEvents = 30;
constexpr ImVec4 kWarning = theme::kWarning;
constexpr ImVec4 kLowBar = theme::kMagenta;
constexpr ImVec4 kFriendBar = theme::kGreen;
constexpr ImVec4 kRivalBar = theme::kRed;
constexpr float kFeelingWidth = 120.0F;
constexpr float kAffinityWidth = 90.0F;
// Rows of relationships shown before the table scrolls.
constexpr float kVisibleBonds = 6.0F;
constexpr float kMinRecentHeight = 160.0F;

void NeedBar(const char* name, std::int32_t value) {
    ImGui::TextUnformatted(name);
    ImGui::SameLine(kNeedLabelWidth);
    const bool low = value < kLowNeed;
    if (low) {
        ImGui::PushStyleColor(ImGuiCol_PlotHistogram, kLowBar);
    }
    const std::string text = std::to_string(value);
    theme::Bar(static_cast<float>(value) /
                           static_cast<float>(sim::Needs::kMax),
                       ImVec2{-1.0F, 0.0F}, text.c_str());
    if (low) {
        ImGui::PopStyleColor();
    }
}

// Who the robot knows, warmest first; clicking a name selects that robot.
std::optional<InspectorRequest> DrawBonds(const RobotSocial& social,
                                   const WorldFrame& frame,
                                   const CityView& city,
                                   const SimulationHost& host) {
    std::optional<InspectorRequest> result;
    std::vector<const sim::Bond*> bonds;
    for (const sim::Bond& bond : social.bonds) {
        bonds.push_back(&bond);
    }
    std::ranges::sort(bonds, std::greater{}, &sim::Bond::affinity);
    if (bonds.empty()) {
        ImGui::TextDisabled("Has not got to know anyone yet");
        return result;
    }
    const float rows =
        std::min(static_cast<float>(bonds.size()), kVisibleBonds) + 1.0F;
    const ImVec2 size{0.0F, rows * ImGui::GetFrameHeightWithSpacing()};
    if (!ImGui::BeginTable("bonds", 3,
                           ImGuiTableFlags_RowBg |
                               ImGuiTableFlags_BordersInnerV |
                               ImGuiTableFlags_ScrollY,
                           size)) {
        return result;
    }
    ImGui::TableSetupScrollFreeze(0, 1);
    ImGui::TableSetupColumn("Robot");
    ImGui::TableSetupColumn("Feels", ImGuiTableColumnFlags_WidthFixed,
                            kFeelingWidth);
    ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthFixed,
                            kAffinityWidth);
    ImGui::TableHeadersRow();
    for (const sim::Bond* bond : bonds) {
        ImGui::PushID(static_cast<int>(bond->robot.value));
        ImGui::TableNextRow();
        ImGui::TableNextColumn();
        const std::string name = Name(frame, bond->robot);
        if (auto link = RobotLink(name, ShowRobot(frame, city, bond->robot))) {
            result = link;
        }
        ImGui::SetItemTooltip("%u talks, last %s. Double-click to look at.",
                              bond->talks,
                              sim::FormatTime(bond->lastTalk).c_str());
        ImGui::TableNextColumn();
        const std::string_view level = sim::BondLevelName(bond->level);
        if (bond->level == sim::BondLevel::Rival) {
            ImGui::TextColored(kWarning, "%.*s",
                               static_cast<int>(level.size()), level.data());
        } else if (bond->level == sim::BondLevel::Acquaintance) {
            ImGui::TextDisabled("%.*s", static_cast<int>(level.size()),
                                level.data());
        } else {
            ImGui::Text("%.*s", static_cast<int>(level.size()), level.data());
        }
        ImGui::TableNextColumn();
        // Liking fills the bar green, dislike red.
        ImGui::PushStyleColor(ImGuiCol_PlotHistogram,
                              bond->affinity < 0 ? kRivalBar : kFriendBar);
        const std::string value = std::to_string(bond->affinity);
        theme::Bar(static_cast<float>(std::abs(bond->affinity)) /
                               static_cast<float>(sim::Bond::kMaxAffinity),
                           ImVec2{-1.0F, 0.0F}, value.c_str());
        ImGui::PopStyleColor();
        ImGui::PopID();
    }
    ImGui::EndTable();
    return result;
}

// The rides of the walk this robot is in, read from the steps it saved when it
// set off (task O, step O3d took the frame's copy of the ride away, so the
// steps are what the page has to ask): one leg per ride step, in the order the
// trip takes them, filled as the metro would have answered with it - the two
// stations of its stops, the train that run of the line's service day belongs
// to, and on which side of its line it runs, which is where its platform is.
// A ride step whose stop has no platform of the city is skipped: the page
// would have nothing to name.
std::vector<sim::Leg> RidingLegs(const RobotFrame& robot, const sim::City& map,
                                 const sim::Metro& metro) {
    std::vector<sim::Leg> legs;
    if (!robot.route) {
        return legs;
    }
    // Which station a stop of the line's saved cycle stands at: its platform
    // names the station it was built for (task N laid one per station per
    // track, and none at a reversal).
    const auto stationOf = [&](std::uint32_t line,
                               std::uint32_t stop) -> std::optional<std::uint32_t> {
        if (line >= map.lines.size() || stop >= map.lines[line].stops.size()) {
            return {};
        }
        const std::uint32_t platform = map.lines[line].stops[stop].platform;
        if (platform == sim::kNoPlatform ||
            platform >= map.guideway.platforms.size()) {
            return {};
        }
        const std::uint32_t station = map.guideway.platforms[platform].station;
        if (station >= map.stations.size()) {
            return {};
        }
        return station;
    };
    for (const sim::RouteStep& step : *robot.route) {
        if (step.kind != sim::StepKind::Ride) {
            continue;
        }
        const auto from = stationOf(step.line, step.fromStop);
        const auto to = stationOf(step.line, step.toStop);
        if (!from || !to) {
            continue;
        }
        // Up runs from a line's first station to its last: the same test the
        // metro's own legs use, so the page names the same train end.
        const auto boardAt = metro.IndexOn(step.line, *from);
        const auto alightAt = metro.IndexOn(step.line, *to);
        legs.push_back(sim::Leg{.line = step.line,
                                .direction = boardAt && alightAt && *alightAt > *boardAt
                                                ? sim::Direction::Up
                                                : sim::Direction::Down,
                                .fromStation = *from,
                                .toStation = *to,
                                // The step runs from doors open to doors shut.
                                .departs = step.starts + sim::kDwellMinutes,
                                .arrives = step.ends - sim::kDwellMinutes,
                                .train = metro.TrainOfRun(step.line, step.run),
                                .run = step.run,
                                .fromStop = step.fromStop,
                                .toStop = step.toStop});
    }
    return legs;
}

// How worn the robot is: wear caps its condition, and at the end of the bar
// it is scrapped.
void DrawWear(const RobotFrame& robot) {
    ImGui::TextUnformatted("Wear");
    ImGui::SameLine(kNeedLabelWidth);
    const bool failing = robot.wear > kFailingWear;
    if (failing) {
        ImGui::PushStyleColor(ImGuiCol_PlotHistogram, kLowBar);
    }
    const std::string text = std::format("{}, {} days old", robot.wear, robot.age);
    theme::Bar(static_cast<float>(robot.wear) /
                           static_cast<float>(sim::kMaxWear),
                       ImVec2{-1.0F, 0.0F}, text.c_str());
    if (failing) {
        ImGui::PopStyleColor();
    }
    ImGui::SetItemTooltip(
        "Lasting damage. Condition can't go above %d; hospitals take some wear "
        "away, and at %d the robot is scrapped.",
        sim::kMaxWear - robot.wear, sim::kMaxWear);
}

// REQ-066
// The five parts of the body, each a bar of its condition (the hands with what
// they hold), and what the body means for the robot (task L, step L15). The
// rows and the sentences come from BodyLists.
void DrawBody(const RobotFrame& robot, const sim::BodySettings& settings) {
    theme::Section("Body");
    for (const BodyRow& row : BodyRows(robot)) {
        ImGui::TextUnformatted(row.part.c_str());
        ImGui::SameLine(kNeedLabelWidth);
        const bool low = !row.lost && row.condition < kLowNeed;
        if (low) {
            ImGui::PushStyleColor(ImGuiCol_PlotHistogram, kLowBar);
        }
        std::string text = row.lost ? std::string{"lost"} : std::to_string(row.condition);
        if (!row.held.empty()) {
            text += ", holds " + row.held;
        }
        theme::Bar(row.lost ? 0.0F
                                    : static_cast<float>(row.condition) /
                                          static_cast<float>(sim::kWholePart),
                           ImVec2{-1.0F, 0.0F}, text.c_str());
        if (low) {
            ImGui::PopStyleColor();
        }
    }
    for (const std::string& sentence : BodySentences(robot, settings)) {
        ImGui::BulletText("%s", sentence.c_str());
    }
}

// How the robot is doing at work: a bar toward the next promotion, red
// when it is on thin ice.
void DrawPerformance(const RobotFrame& robot, const sim::SimSettings& settings) {
    if (robot.performance < 0) {
        const float risk = static_cast<float>(-robot.performance) /
                           static_cast<float>(-settings.careers.firingPerformance);
        ImGui::PushStyleColor(ImGuiCol_PlotHistogram, kLowBar);
        theme::Bar(risk, ImVec2{-1.0F, 0.0F},
                           std::format("doing poorly ({})", robot.performance).c_str());
        ImGui::PopStyleColor();
        ImGui::SetItemTooltip("Fired at %d", settings.careers.firingPerformance);
        return;
    }
    if (robot.jobLevel >= sim::kMaxJobLevel) {
        ImGui::TextDisabled("Top of the ladder");
        return;
    }
    const std::int32_t target = sim::PromotionTarget(robot.jobLevel);
    theme::Bar(static_cast<float>(robot.performance) /
                           static_cast<float>(target),
                       ImVec2{-1.0F, 0.0F},
                       std::format("{} / {} to promotion", robot.performance, target)
                           .c_str());
}

// What the robot remembers, newest first. A memory of a robot still in the
// city links to it, else a memory of a place links to the room.
// REQ-087
// The saved route as a table: its times, what each step is, and a link for each
// building, room, line and station it names; the step under way is marked
// (task O, step O11; the rows come from RouteLists.cpp).
std::optional<InspectorRequest> DrawRoute(const RobotFrame& robot, const CityView& city,
                                          double now) {
    std::optional<InspectorRequest> result;
    const std::vector<RouteRow> rows = RouteRows(robot, city.City(), now);
    if (rows.empty() ||
        !ImGui::TreeNode(std::format("Route ({} steps)##route", rows.size()).c_str())) {
        return result;
    }
    const float height =
        (std::min(static_cast<float>(rows.size()), 8.0F) + 1.0F) * ImGui::GetFrameHeightWithSpacing();
    if (ImGui::BeginTable("route", 3, ImGuiTableFlags_RowBg | ImGuiTableFlags_ScrollY,
                          ImVec2{0.0F, height})) {
        ImGui::TableSetupScrollFreeze(0, 1);
        ImGui::TableSetupColumn("Time", ImGuiTableColumnFlags_WidthFixed, 90.0F);
        ImGui::TableSetupColumn("Step");
        ImGui::TableSetupColumn("Names");
        ImGui::TableHeadersRow();
        for (std::size_t index = 0; index < rows.size(); ++index) {
            const RouteRow& row = rows[index];
            ImGui::PushID(static_cast<int>(index));
            ImGui::TableNextRow();
            if (row.current) {
                ImGui::TableSetBgColor(ImGuiTableBgTarget_RowBg1,
                                       ImGui::GetColorU32(ImGuiCol_HeaderActive));
            }
            ImGui::TableNextColumn();
            ImGui::Text("%s", Clock(static_cast<sim::Tick>(row.starts)).c_str());
            ImGui::TableNextColumn();
            ImGui::TextUnformatted(row.text.c_str());
            ImGui::TableNextColumn();
            const auto follow = [&](std::optional<InspectorRequest> link) {
                if (link) {
                    result = link;
                }
                ImGui::SameLine();
            };
            if (row.building.IsValid()) {
                follow(BuildingLink(city, row.building, ""));
            }
            if (row.room.IsValid()) {
                follow(RoomLink(city, row.room, ""));
            }
            if (row.station) {
                follow(StationLink(city, *row.station, ""));
            }
            if (row.line) {
                follow(LineLink(*row.line, ""));
            }
            ImGui::NewLine();
            ImGui::PopID();
        }
        ImGui::EndTable();
    }
    ImGui::TreePop();
    return result;
}

std::optional<InspectorRequest> DrawMemories(const RobotSocial& social, const WorldFrame& frame,
                                             const CityView& city) {
    std::optional<InspectorRequest> result;
    if (social.memories.empty()) {
        ImGui::TextDisabled("Nothing memorable yet");
        return result;
    }
    std::size_t index = 0;
    for (const sim::Memory& memory : social.memories | std::views::reverse) {
        ++index;
        const std::string text = std::format(
            "{}  {}", sim::FormatTime(memory.tick),
            sim::MemoryText(memory.kind,
                            memory.robot.IsValid() ? Name(frame, memory.robot)
                                                   : std::string{},
                            memory.room.IsValid() ? RoomLabel(city, memory.room)
                                                  : std::string{}));
        std::optional<InspectorRequest> target;
        if (memory.robot.IsValid() && SimulationHost::FindRobot(frame, memory.robot) != nullptr) {
            target = InspectorRequest{.selection = ShowRobot(frame, city, memory.robot)};
        } else if (memory.room.IsValid() && city.Rooms().Find(memory.room)) {
            target = InspectorRequest{.selection = ShowRoom(city, memory.room)};
        }
        if (!target) {
            ImGui::TextWrapped("%s", text.c_str());
            continue;
        }
        if (auto link = LinkTo(std::format("{}##memory{}", text, index), *target)) {
            result = link;
        }
    }
    return result;
}

}  // namespace

std::optional<InspectorRequest> DrawRobot(const RobotFrame& robot,
                                          const WorldFrame& frame,
                                          const CityView& city,
                                          const SimulationHost& host,
                                          bool& cameraLocked) {
    std::optional<InspectorRequest> result;
    const auto follow = [&](const std::optional<InspectorRequest>& link) {
        if (link) {
            result = *link;
        }
    };
    Title(Name(frame, robot.id));
    if (const RobotInfo* info = SimulationHost::FindRobotInfo(frame, robot.id)) {
        ImGui::TextDisabled("Likes %s",
                            sim::InterestList(info->interests).c_str());
    }
    if (DrawCameraRows(city, cameraLocked)) {
        result = InspectorRequest{.selection = ShowRobot(frame, city, robot.id),
                                  .jumpToRobot = true};
    }
    // REQ-351
    if (ImGui::SmallButton(host.IsSkipping() ? "Stop skipping (J)###skip" : "Skip to next event (J)###skip")) {
        result = InspectorRequest{.toggleSkip = true};
    }
    ImGui::SetItemTooltip("Run the city until this robot sets off, arrives, starts or ends work, or has news");

    switch (robot.activity) {
        case sim::RobotActivity::Resting: {
            if (robot.nextActionAt == sim::kNoCommute) {
                ImGui::TextUnformatted("Resting at home");
                break;
            }
            const bool goingOut = robot.nextActionAt < robot.commuteAt;
            ImGui::Text("Resting at home, %s at %s",
                        goingOut ? "going out" : "leaves for work",
                        Clock(robot.nextActionAt).c_str());
            break;
        }
        case sim::RobotActivity::Working:
        case sim::RobotActivity::Visiting:
            ImGui::Text("%s until %s",
                        robot.activity == sim::RobotActivity::Working
                            ? "Working"
                            : "Out",
                        Clock(robot.nextActionAt).c_str());
            follow(RoomLink(city, robot.location, "at "));
            break;
        case sim::RobotActivity::Walking: {
            const auto& stations = city.City().stations;
            const sim::Metro& metro = city.Transit();
            // The metro part of the walk comes from the steps the robot saved
            // when it set off (step O3d took the frame's copy of the ride away
            // with it): the rides it is taking, and with `RideOf` the minute it
            // stepped onto its boarding platform, which is when it stopped being
            // a robot on foot.
            const std::vector<sim::Leg> legs = RidingLegs(robot, city.City(), metro);
            const auto span =
                robot.route ? sim::RideOf(*robot.route)
                            : std::optional<sim::RideSpan>{};
            const auto name = [&](std::uint32_t station) -> const std::string& {
                return stations[station].name;
            };
            // A train is named after the end of the line it runs to.
            const auto toward = [&](const sim::Leg& leg) -> const std::string& {
                const auto& line = metro.Lines()[leg.line].stations;
                return name(leg.direction == sim::Direction::Up ? line.back()
                                                                   : line.front());
            };
            const auto now = static_cast<double>(frame.tick);
            std::string doing;
            if (legs.empty() || !span) {
                doing = "Walking";
            } else if (now < span->boardsAt) {
                doing = std::format("Walking to {} station, metro to {}",
                                    name(legs.front().fromStation),
                                    name(legs.back().toStation));
                if (legs.size() > 1) {
                    doing += std::format(" changing at {}",
                                         name(legs.front().toStation));
                }
            } else {
                doing = std::format("Walking from {} station",
                                    name(legs.back().toStation));
                for (std::size_t index = 0; index < legs.size(); ++index) {
                    const sim::Leg& leg = legs[index];
                    if (now < leg.departs - sim::kDwellMinutes) {
                        doing = std::format("{} at {} for the {} train toward {}",
                                            index == 0 ? "Waiting" : "Changing",
                                            name(leg.fromStation),
                                            sim::FormatClock(static_cast<std::uint32_t>(
                                                std::fmod(leg.departs, sim::kMinutesPerDay))),
                                            toward(leg));
                        break;
                    }
                    if (now < leg.arrives) {
                        doing = std::format("On the train toward {}, off at {}", toward(leg),
                                            name(leg.toStation));
                        break;
                    }
                }
            }
            ImGui::Text("%s, arrives %s", doing.c_str(), Clock(robot.nextActionAt).c_str());
            // On a train, or waiting for one: the camera can go to it.
            for (const sim::Leg& leg : legs) {
                if (span && now >= span->boardsAt && now < leg.arrives) {
                    // REQ-343
                    const auto ridden = RiddenAt(*robot.route, city.City(), metro, now);
                    if (ridden && ridden->aboard) {
                        follow(TrainLink(ridden->car, CarName(ridden->car)));
                    }
                    if (ImGui::SmallButton("Look at the train")) {
                        result = InspectorRequest{.selection = ShowRobot(frame, city, robot.id),
                                                  .jumpToTrain = ridden ? ridden->car : TrainCar{.line = leg.line, .train = leg.train}};
                    }
                    ImGui::SetItemTooltip("Move the camera to the train once");
                    break;
                }
            }
            // The lines of the ride, each a link to its page.
            for (std::size_t index = 0; index < legs.size(); ++index) {
                if (index > 0) {
                    ImGui::SameLine();
                }
                follow(LineLink(legs[index].line, index == 0 ? "by " : "then "));
            }
            follow(RoomLink(city, robot.destination, "to "));
            follow(DrawRoute(robot, city, now));
            break;
        }
    }

    theme::Section("Needs");
    NeedBar("Charge", robot.needs.charge);
    NeedBar("Condition", robot.needs.condition);
    NeedBar("Social", robot.needs.social);
    NeedBar("Fun", robot.needs.fun);
    DrawWear(robot);
    DrawBody(robot, frame.settings.body);
    follow(robot.uniform ? DrawBackpack(frame, city, robot.id) : DrawGoods(frame, city, robot.id, "Carries"));
    follow(DrawDeliveries(frame, city, robot.id));
    ImGui::Text("Credits: %lld", static_cast<long long>(robot.credits));
    if (robot.rentOwed > 0) {
        ImGui::TextColored(kWarning, "Behind on rent: owes %lld cr",
                           static_cast<long long>(robot.rentOwed));
    }
    if (frame.economy != nullptr) {
        const EconomyFrame& economy = *frame.economy;
        // Each link draws its own name: text before it, then SameLine.
        ImGui::Text("Savings: %lld cr at", static_cast<long long>(robot.savings));
        ImGui::SameLine();
        follow(AccountLink(frame, city, robot.bank, ""));
        if (const sim::Loan* loan = economy.LoanOf(robot.id)) {
            ImGui::TextColored(kWarning, "Owes %lld cr to", static_cast<long long>(loan->owed));
            ImGui::SameLine();
            follow(AccountLink(frame, city, loan->lender, ""));
        }
        // Its home, apartments it lets, and organizations it owns part of.
        const sim::EntityId landlord = economy.OwnerOf(robot.apartment);
        if (landlord == robot.id) {
            ImGui::TextUnformatted("Owns its home");
        } else if (landlord.IsValid()) {
            ImGui::TextUnformatted("Rents its home from");
            ImGui::SameLine();
            follow(AccountLink(frame, city, landlord, ""));
        }
        std::vector<sim::EntityId> let;
        if (economy.owners != nullptr) {
            for (const auto& [room, owner] : *economy.owners) {
                if (owner == robot.id && room != robot.apartment.value) {
                    let.push_back(sim::EntityId{room});
                }
            }
        }
        std::ranges::sort(let);  // The owners map is unordered.
        if (!let.empty()) {
            ImGui::Text("Lets %zu apartment%s:", let.size(), let.size() == 1 ? "" : "s");
            ImGui::Indent();
            for (const sim::EntityId room : let) {
                follow(RoomLink(city, room, ""));
            }
            ImGui::Unindent();
        }
        bool partOwner = false;
        for (const sim::Organization& organization : economy.organizations) {
            if (!std::ranges::contains(organization.owners, robot.id, &sim::Share::owner)) {
                continue;
            }
            if (!partOwner) {
                ImGui::TextUnformatted("Owns part of:");
                partOwner = true;
            }
            ImGui::Indent();
            follow(OrganizationLink(frame, organization.id, ""));
            ImGui::Unindent();
        }
    }

    // Gang membership.
    if (frame.gangs != nullptr && robot.gang.IsValid()) {
        const sim::Gang* gang = nullptr;
        for (const sim::Gang& g : *frame.gangs) {
            if (g.id == robot.gang) {
                gang = &g;
                break;
            }
        }
        if (gang) {
            theme::Section("Gang");
            follow(GangLink(frame, gang->id, ""));
        }
    }
    if (robot.arrests > 0) {
        // Once, on its own line; robots that left their gang still see it.
        ImGui::Text("Arrests: %u", robot.arrests);
    }

    if (const RobotInfo* info = SimulationHost::FindRobotInfo(frame, robot.id)) {
        theme::Section("Home and work");
        follow(RoomLink(city, robot.apartment, "Home: "));
        if (const auto home = city.Rooms().Find(robot.apartment)) {
            ImGui::TextDisabled("%u cr a night", home->room->rent);
        }
        if (const auto work = city.Rooms().Find(robot.workspace)) {
            follow(RoomLink(city, robot.workspace, "Work: "));
            if (frame.economy != nullptr) {
                follow(AccountLink(frame, city, frame.economy->OwnerOf(robot.workspace),
                                   "Employer: "));
            }
            const sim::Shift shift = sim::JobShift(*work, robot.id);
            // The level's wage at the share of it the employer pays now.
            std::int64_t pay = sim::WageAtLevel(shift.wage, robot.jobLevel);
            if (frame.economy != nullptr) {
                if (const sim::Organization* employer =
                        frame.economy->FindOrganization(frame.economy->OwnerOf(robot.workspace))) {
                    pay = pay * employer->payPercent / 100;
                }
            }
            pay -= pay * frame.settings.economy.wageTaxPercent / 100;  // After City Hall's share.
            const std::string job = std::format(
                "{}{}, {}-{}, {} cr a shift after tax", sim::JobTitle(robot.jobLevel),
                sim::IsVenue(work->room->kind) ? " on the staff" : "",
                sim::FormatClock(shift.startMinute),
                sim::FormatClock((shift.startMinute + shift.lengthMinutes) % sim::kMinutesPerDay),
                pay);
            ImGui::TextDisabled("%s", job.c_str());
            DrawPerformance(robot, frame.settings);
            // A builder: its job is a site's office, the only room of a
            // building going up anyone works in (ProjectLists' rule), so the
            // project raising that building is the site it works on.
            if (work->room->kind == sim::RoomKind::SiteOffice) {
                ImGui::TextUnformatted("Building the site:");
                ImGui::SameLine();
                follow(ProjectLink(city, frame, work->building->id, ""));
            }
        } else {
            ImGui::TextColored(kWarning, "Out of work, looking for a job");
        }
        std::string daysOff;
        for (std::uint32_t day = 0; day < sim::kDaysPerWeek; ++day) {
            if (((info->daysOff >> day) & 1U) != 0) {
                daysOff += std::format("{}{}", daysOff.empty() ? "" : ", ",
                                       sim::WeekdayName(day));
            }
        }
        ImGui::TextDisabled("Days off: %s", daysOff.c_str());
    }

    if (const RobotSocial* social = SimulationHost::FindSocial(frame, robot.id)) {
        theme::Section("Relationships");
        if (auto link = DrawBonds(*social, frame, city, host)) {
            result = link;
        }
        theme::Section("Memories");
        follow(DrawMemories(*social, frame, city));
    }

    // The robot's saved story, newest first: the chronicle outlives the event
    // log below, so what shaped a robot years ago is still readable. Drawn in
    // InspectorHistory.cpp, as this file is near its token budget.
    DrawRobotHistory(robot, frame, city, &result);

    theme::Section("Recent");
    const float recentHeight =
        std::max(ImGui::GetContentRegionAvail().y, kMinRecentHeight);
    if (ImGui::BeginChild("recent", ImVec2{0.0F, recentHeight},
                          ImGuiChildFlags_Borders)) {
        for (const std::string& event :
             host.RecentEvents(robot.id, kRecentEvents)) {
            ImGui::TextWrapped("%s", event.c_str());
        }
        // Follow new events unless the player scrolled up.
        if (ImGui::GetScrollY() >= ImGui::GetScrollMaxY()) {
            ImGui::SetScrollHereY(1.0F);
        }
    }
    ImGui::EndChild();
    return result;
}

}  // namespace mechapunk
