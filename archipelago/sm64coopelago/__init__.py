import typing

from BaseClasses import Item, ItemClassification, Location, LocationProgressType, Region, Tutorial
from ..AutoWorld import World, WebWorld

from .Items import item_data_table, action_item_data_table, cannon_item_data_table, item_table, SM64Item
from .Locations import location_table, SM64Location, coin_courses, coin_location_name
from .Options import sm64_options_groups, SM64Options
from .Rules import set_rules, move_bit
from .Regions import create_regions, create_coin_locations, sm64_level_to_entrances, SM64Levels

# Victory for romhacks is the Grand Star; the game reports it through the client.


class SM64CoopelagoWeb(WebWorld):
    tutorials = [Tutorial(
        "Multiworld Setup Guide",
        "How to play SM64 Coopelago.",
        "English",
        "setup_en.md",
        "setup/en",
        ["JuanFunkin"]
    )]

    option_groups = sm64_options_groups


class SM64CoopelagoWorld(World):
    """
    Super Mario 64 (sm64coopdx) as an Archipelago game: stars, shuffled moves including Swim and Carry,
    entrance randomizer, coinsanity and romhacks.
    """

    game: str = "SM64 Coopelago"
    topology_present = False

    web = SM64CoopelagoWeb()

    item_name_to_id = item_table
    location_name_to_id = location_table

    required_client_version = (0, 5, 0)

    area_connections: typing.Dict[int, int]

    options_dataclass = SM64Options

    number_of_stars: int
    move_rando_bitvec: int
    filler_count: int
    star_costs: typing.Dict[str, int]

    @property
    def is_romhack(self) -> bool:
        return self.options.romhack != self.options.romhack.option_vanilla

    def generate_early(self):
        self.area_connections = {}
        self.move_rando_bitvec = 0
        if self.options.enable_move_rando:
            for action in self.options.move_rando_actions.value:
                self.move_rando_bitvec |= move_bit(action)

        max_stars = 120
        if not self.options.enable_coin_stars:
            max_stars -= 15
        max_stars -= bin(self.move_rando_bitvec).count("1")
        self.number_of_stars = min(self.options.amount_of_stars.value, max_stars)
        self.filler_count = max_stars - self.number_of_stars
        costs = {
            'FirstBowserDoorCost': self.options.first_bowser_star_door_cost,
            'BasementDoorCost': self.options.basement_star_door_cost,
            'SecondFloorDoorCost': self.options.second_floor_star_door_cost,
            'MIPS1Cost': self.options.mips1_cost,
            'MIPS2Cost': self.options.mips2_cost,
            'StarsToFinish': self.options.stars_to_finish,
        }
        self.star_costs = {name: round(option.value * self.number_of_stars / 100) for name, option in costs.items()}
        # Nudge MIPS 1 to match vanilla on default percentage
        if self.number_of_stars == 120 and self.options.mips1_cost == 12:
            self.star_costs['MIPS1Cost'] = 15
        self.topology_present = bool(self.options.area_rando) and not self.is_romhack

    def create_regions(self):
        if self.is_romhack:
            self.create_romhack_regions()
            return
        create_regions(self.multiworld, self.options, self.player)
        if self.options.coinsanity:
            create_coin_locations(self.multiworld, self.player)

    def create_romhack_regions(self):
        menu = Region("Menu", self.player, self.multiworld)
        self.multiworld.regions.append(menu)
        for number in range(1, self.options.romhack_stars.value + 1):
            name = f"Romhack Star {number}"
            menu.locations.append(SM64Location(self.player, name, location_table[name], menu))
        if self.options.coinsanity:
            for course in range(1, 16):
                for number in range(1, self.options.romhack_coins.value + 1):
                    name = f"Romhack Course {course}: Coin {number}"
                    location = SM64Location(self.player, name, location_table[name], menu)
                    location.progress_type = LocationProgressType.EXCLUDED
                    menu.locations.append(location)

    def set_rules(self):
        if not self.is_romhack:
            set_rules(self.multiworld, self.options, self.player, self.area_connections, self.star_costs,
                      self.move_rando_bitvec)
            if self.topology_present:
                for entrance, destination in self.area_connections.items():
                    self.multiworld.spoiler.set_entrance(
                        sm64_level_to_entrances[entrance] + " Entrance",
                        sm64_level_to_entrances[destination],
                        'entrance', self.player)
            return

        # Romhacks have no hand written logic, so the moves are spread over the first half of the star checks.
        moves = [name for name in action_item_data_table if self.has_move_item(name)]
        total = self.options.romhack_stars.value
        for number in range(1, total + 1):
            needed = min(len(moves), number * 2 * len(moves) // total)
            if needed:
                location = self.multiworld.get_location(f"Romhack Star {number}", self.player)
                location.access_rule = lambda state, n=needed: \
                    sum(state.has(move, self.player) for move in moves) >= n
        self.multiworld.completion_condition[self.player] = lambda state: state.has_all(moves, self.player)

    def has_move_item(self, name: str) -> bool:
        return name != "Double Jump" and bool(self.move_rando_bitvec & move_bit(name))

    def create_item(self, name: str) -> Item:
        data = item_data_table[name]
        return SM64Item(name, data.classification, data.code, self.player)

    def create_items(self):
        pool = [self.create_item(name) for name in action_item_data_table if self.has_move_item(name)]

        if not self.is_romhack:
            pool += [self.create_item("Power Star") for _ in range(self.number_of_stars)]
            if self.options.enable_coin_stars == "vanilla":
                # 15 of those stars sit, locked, on the 100 coin locations
                del pool[-15:]
            if self.options.progressive_keys:
                pool += [self.create_item("Progressive Key") for _ in range(2)]
            else:
                pool += [self.create_item("Basement Key"), self.create_item("Second Floor Key")]
            pool += [self.create_item(cap) for cap in ("Wing Cap", "Metal Cap", "Vanish Cap")]
            if self.options.buddy_checks:
                pool += [self.create_item(cannon) for cannon in cannon_item_data_table]
            else:
                for cannon in cannon_item_data_table:
                    course = cannon.split()[-1]
                    self.multiworld.get_location(f"{course}: Bob-omb Buddy", self.player) \
                        .place_locked_item(self.create_item(cannon))
            if self.options.enable_coin_stars == "vanilla":
                for short, number, _ in coin_courses[:15]:
                    self.multiworld.get_location(f"{short}: 100 Coins", self.player) \
                        .place_locked_item(self.create_item("Power Star"))

        unfilled = len(self.multiworld.get_unfilled_locations(self.player))
        pool += [self.create_item(self.get_filler_item_name()) for _ in range(unfilled - len(pool))]
        self.multiworld.itempool += pool

    def get_filler_item_name(self) -> str:
        return "1Up Mushroom"

    def fill_slot_data(self):
        coin_counts = [0] * 24
        if self.options.coinsanity:
            if self.is_romhack:
                coin_counts[:15] = [self.options.romhack_coins.value] * 15
            else:
                for _, course, total in coin_courses:
                    coin_counts[course - 1] = total
        return {
            "AreaRando": {str(k): v for k, v in self.area_connections.items()},
            "MoveRandoVec": self.move_rando_bitvec,
            "DeathLink": self.options.death_link.value,
            "CompletionType": self.options.completion_type.value,
            "Romhack": self.options.romhack.current_key,
            "RomhackStars": self.options.romhack_stars.value if self.is_romhack else 0,
            "CoinCounts": coin_counts,
            "BuddyChecks": self.options.buddy_checks.value,
            **self.star_costs
        }

    def extend_hint_information(self, hint_data: typing.Dict[int, typing.Dict[int, str]]):
        if not self.topology_present:
            return
        er_hint_data = {}
        for entrance, destination in self.area_connections.items():
            regions = [self.multiworld.get_region(sm64_level_to_entrances[destination], self.player)]
            entrance_name = sm64_level_to_entrances[entrance]
            if regions[0].name.startswith("Tiny-Huge Island ("):
                regions = [self.multiworld.get_region("Tiny-Huge Island", self.player)]
            regions += getattr(regions[0], "subregions", [])
            for region in regions:
                for location in region.locations:
                    er_hint_data[location.address] = entrance_name
        hint_data[self.player] = er_hint_data
