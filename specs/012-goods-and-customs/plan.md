# Implementation Plan: Goods Made, Imported and Delivered

**Branch**: `012-goods-and-customs` (work on `master`) | **Date**: 2026-12-30 | **Spec**: [spec.md](./spec.md)

## Summary

The items a city is stocked with become goods that run out and come back. Venues, homes, workers and clinics use them; factories, foundries and assembly lines make them; customs in City Hall imports and exports them by intercity train; couriers of a new kind of company carry them on foot. A new class `TradeRules` holds the rules, beside `World`, with its saved state in `WorldState::trade`. It carries out REQ-263. Reasons: [research.md](./research.md).

## Technical Context

**Language/Version**: C++23

**Primary Dependencies**: none new

**Storage**: JSON saves; one version a story, from 97 ([data-model.md](./data-model.md))

**Testing**: GoogleTest through ctest; functional claims; the 40 day run for balance

**Target Platform**: Windows

**Project Type**: desktop game with a headless simulation library

**Performance Goals**: the limits of `quality.md`: 10000 robots at 1000 minutes a second or more in at most 64 MB (1912 and 49 MB on 2026-12-29)

**Constraints**: deterministic; money and items add up; no file over 10,000 and no module over 25,000 tokens

**Scale/Scope**: about 16,000 units and 800 courier trips a day in a city of 10,000 (estimate, R3)

## Constitution Check

| Principle | Holds because |
|---|---|
| I. Determinism | Orders, batches and couriers go by id and fixed ties; no new draw from the saved stream; all numbers are settings |
| II. Money | `Pay` and `Sell` inside the city, `ChangeMoney` for imports and exports with reasons of their own |
| III. Saves | A version and a fixture a story; load checks as data-model.md lists |
| IV. No teleporting | Couriers and shoppers walk routes of `PlanRoute`. Goods may move unseen only between train and customs, and back to a seller when a delivery fails |
| V. Small modules | New files and modules; `World.hpp` gets three lines (R10) |
| Gates 1 to 4 | REQ-322 to REQ-327, budget check, review before they are ticked |

Checked again after the design: no violations. Watch: `construction-demolition` has 196 tokens left, so `World.hpp` may not grow by more.

## Requirements

| REQ | Story | Rule |
|---|---|---|
| REQ-322 | 1 | Goods are used, bought by robots and fitted as parts |
| REQ-323 | 2 | Customs imports for a fee |
| REQ-324 | 3 | Factories, foundries and assembly lines make goods |
| REQ-325 | 4 | Courier companies carry goods by way of warehouses |
| REQ-326 | 4 | The surplus is exported |
| REQ-327 | 5 | Pages and statistics; items add up every night |

## Project Structure

```text
specs/012-goods-and-customs/   spec, plan, research, data-model, contracts/goods-flow, quickstart, tasks
docs/requirements/goods-and-trade.md (new)

sim/include/mechapunk/sim/Trade.hpp (new)     Good, Batch, Delivery, GoodsBooks, Trade
sim/include/mechapunk/sim/TradeSettings.hpp (new)
sim/src/TradeRules.hpp (new)                  the class, internal
sim/src/TradeStock.cpp (new)                  add, take, merge, sweep, targets, books
sim/src/TradeUse.cpp (new)                    guests, homes, tools, parts, shopping
sim/src/TradeCustoms.cpp (new)                imports, exports, trains
sim/src/TradeMaking.cpp (new)                 batches
sim/src/TradeOrders.cpp (new)                 orders, sources, payment, closed rooms
sim/src/TradeCouriers.cpp (new)               the courier's shift
sim/src/CourierFirms.cpp (new)                depots and their companies
sim/src/ValidationTrade.cpp (new)
sim/src/{Arrivals,Outings,BodyRepairs,LifeCycle,Newcomers,Settlement,Money,Units,City,CityStocking}.cpp   calls
app/InspectorGoods.cpp, app/StatisticsGoods.cpp (new), app/GoodsLists.hpp/.cpp (new, tested)
tests/Trade*Tests.cpp (new, one a file above), tests/functional/GoodsClaims.cpp (new)
```
