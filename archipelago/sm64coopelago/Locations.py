from BaseClasses import Location

class SM64Location(Location):
    game: str = "SM64 Coopelago"

#Bob-omb Battlefield
locBoB_table = {
    "BoB: Big Bob-Omb on the Summit": 6464000,
    "BoB: Footrace with Koopa The Quick": 6464001,
    "BoB: Shoot to the Island in the Sky": 6464002,
    "BoB: Find the 8 Red Coins": 6464003,
    "BoB: Mario Wings to the Sky": 6464004,
    "BoB: Behind Chain Chomp's Gate": 6464005,
    "BoB: Bob-omb Buddy": 6464200,
}

#Whomp's Fortress
locWhomp_table = {
    "WF: Chip Off Whomp's Block": 6464007,
    "WF: To the Top of the Fortress": 6464008,
    "WF: Shoot into the Wild Blue": 6464009,
    "WF: Red Coins on the Floating Isle": 6464010,
    "WF: Fall onto the Caged Island": 6464011,
    "WF: Blast Away the Wall": 6464012,
    "WF: Bob-omb Buddy": 6464201,
}

#Jolly Roger Bay
locJRB_table = {
    "JRB: Plunder in the Sunken Ship": 6464014,
    "JRB: Can the Eel Come Out to Play?": 6464015,
    "JRB: Treasure of the Ocean Cave": 6464016,
    "JRB: Red Coins on the Ship Afloat": 6464017,
    "JRB: Blast to the Stone Pillar": 6464018,
    "JRB: Through the Jet Stream": 6464019,
    "JRB: Bob-omb Buddy": 6464202,
}


#Cool, Cool Mountain
locCCM_table = {
    "CCM: Slip Slidin' Away": 6464021,
    "CCM: Li'l Penguin Lost": 6464022,
    "CCM: Big Penguin Race": 6464023,
    "CCM: Frosty Slide for 8 Red Coins": 6464024,
    "CCM: Snowman's Lost His Head": 6464025,
    "CCM: Wall Kicks Will Work": 6464026,
    "CCM: Bob-omb Buddy": 6464203,
    "CCM: 1Up Block Near Snowman": 6464215,
    "CCM: 1Up Block Ice Pillar": 6464216,
    "CCM: 1Up Block Secret Slide": 6464217
}

#Big Boo's Haunt
locBBH_table = {
    "BBH: Go on a Ghost Hunt": 6464028,
    "BBH: Ride Big Boo's Merry-Go-Round": 6464029,
    "BBH: Secret of the Haunted Books": 6464030,
    "BBH: Seek the 8 Red Coins": 6464031,
    "BBH: Big Boo's Balcony": 6464032,
    "BBH: Eye to Eye in the Secret Room": 6464033,
    "BBH: 1Up Block Top of Mansion": 6464218
}

#Hazy Maze Cave
locHMC_table = {
    "HMC: Swimming Beast in the Cavern": 6464035,
    "HMC: Elevate for 8 Red Coins": 6464036,
    "HMC: Metal-Head Mario Can Move!": 6464037,
    "HMC: Navigating the Toxic Maze": 6464038,
    "HMC: A-Maze-Ing Emergency Exit": 6464039,
    "HMC: Watch for Rolling Rocks": 6464040,
    "HMC: 1Up Block above Pit": 6464219,
    "HMC: 1Up Block Past Rolling Rocks": 6464220,
}

#Lethal Lava Land
locLLL_table = {
    "LLL: Boil the Big Bully": 6464042,
    "LLL: Bully the Bullies": 6464043,
    "LLL: 8-Coin Puzzle with 15 Pieces": 6464044,
    "LLL: Red-Hot Log Rolling": 6464045,
    "LLL: Hot-Foot-It into the Volcano": 6464046,
    "LLL: Elevator Tour in the Volcano": 6464047
}

#Shifting Sand Land
locSSL_table = {
    "SSL: In the Talons of the Big Bird": 6464049,
    "SSL: Shining Atop the Pyramid": 6464050,
    "SSL: Inside the Ancient Pyramid": 6464051,
    "SSL: Stand Tall on the Four Pillars": 6464052,
    "SSL: Free Flying for 8 Red Coins": 6464053,
    "SSL: Pyramid Puzzle": 6464054,
    "SSL: Bob-omb Buddy": 6464207,
    "SSL: 1Up Block Outside Pyramid": 6464221,
    "SSL: 1Up Block Pyramid Left Path": 6464222,
    "SSL: 1Up Block Pyramid Back": 6464223
}

#Dire, Dire Docks
locDDD_table = {
    "DDD: Board Bowser's Sub": 6464056,
    "DDD: Chests in the Current": 6464057,
    "DDD: Pole-Jumping for Red Coins": 6464058,
    "DDD: Through the Jet Stream": 6464059,
    "DDD: The Manta Ray's Reward": 6464060,
    "DDD: Collect the Caps...": 6464061
}

#Snowman's Land
locSL_table = {
    "SL: Snowman's Big Head": 6464063,
    "SL: Chill with the Bully": 6464064,
    "SL: In the Deep Freeze": 6464065,
    "SL: Whirl from the Freezing Pond": 6464066,
    "SL: Shell Shreddin' for Red Coins": 6464067,
    "SL: Into the Igloo": 6464068,
    "SL: Bob-omb Buddy": 6464209,
    "SL: 1Up Block Near Moneybags": 6464224,
    "SL: 1Up Block inside Igloo": 6464225
}

#Wet-Dry World
locWDW_table = {
    "WDW: Shocking Arrow Lifts!": 6464070,
    "WDW: Top o' the Town": 6464071,
    "WDW: Secrets in the Shallows & Sky": 6464072,
    "WDW: Express Elevator--Hurry Up!": 6464073,
    "WDW: Go to Town for Red Coins": 6464074,
    "WDW: Quick Race Through Downtown!": 6464075,
    "WDW: Bob-omb Buddy": 6464210,
    "WDW: 1Up Block in Downtown": 6464226
}

#Tall, Tall Mountain
locTTM_table = {
    "TTM: Scale the Mountain": 6464077,
    "TTM: Mystery of the Monkey Cage": 6464078,
    "TTM: Scary 'Shrooms, Red Coins": 6464079,
    "TTM: Mysterious Mountainside": 6464080,
    "TTM: Breathtaking View from Bridge": 6464081,
    "TTM: Blast to the Lonely Mushroom": 6464082,
    "TTM: Bob-omb Buddy": 6464211,
    "TTM: 1Up Block on Red Mushroom": 6464227
}

#Tiny-Huge Island
locTHI_table = {
    "THI: Pluck the Piranha Flower": 6464084,
    "THI: The Tip Top of the Huge Island": 6464085,
    "THI: Rematch with Koopa the Quick": 6464086,
    "THI: Five Itty Bitty Secrets": 6464087,
    "THI: Wiggler's Red Coins": 6464088,
    "THI: Make Wiggler Squirm": 6464089,
    "THI: Bob-omb Buddy": 6464212,
    "THI: 1Up Block THI Small near Start": 6464228,
    "THI: 1Up Block THI Large near Start": 6464229,
    "THI: 1Up Block Windy Area": 6464230
}

#Tick Tock Clock
locTTC_table = {
    "TTC: Roll into the Cage": 6464091,
    "TTC: The Pit and the Pendulums": 6464092,
    "TTC: Get a Hand": 6464093,
    "TTC: Stomp on the Thwomp": 6464094,
    "TTC: Timed Jumps on Moving Bars": 6464095,
    "TTC: Stop Time for Red Coins": 6464096,
    "TTC: 1Up Block Midway Up": 6464231,
    "TTC: 1Up Block at the Top": 6464232
}

#Rainbow Ride
locRR_table = {
    "RR: Cruiser Crossing the Rainbow": 6464098,
    "RR: The Big House in the Sky": 6464099,
    "RR: Coins Amassed in a Maze": 6464100,
    "RR: Swingin' in the Breeze": 6464101,
    "RR: Tricky Triangles!": 6464102,
    "RR: Somewhere Over the Rainbow": 6464103,
    "RR: Bob-omb Buddy": 6464214,
    "RR: 1Up Block Top of Red Coin Maze": 6464233,
    "RR: 1Up Block Under Fly Guy": 6464234,
    "RR: 1Up Block On House in the Sky": 6464235
}

loc100Coin_table = {
        "BoB: 100 Coins": 6464006,
        "WF: 100 Coins": 6464013,
        "JRB: 100 Coins": 6464020,
        "CCM: 100 Coins": 6464027,
        "BBH: 100 Coins": 6464034,
        "HMC: 100 Coins": 6464041,
        "LLL: 100 Coins": 6464048,
        "SSL: 100 Coins": 6464055,
        "DDD: 100 Coins": 6464062,
        "SL: 100 Coins": 6464069,
        "WDW: 100 Coins": 6464076,
        "TTM: 100 Coins": 6464083,
        "THI: 100 Coins": 6464090,
        "TTC: 100 Coins": 6464097,
        "RR: 100 Coins": 6464104
}

locPSS_table = {
    "The Princess's Secret Slide Block": 6464126,
    "The Princess's Secret Slide Fast": 6464127,
}

locSA_table = {
    "The Secret Aquarium": 6464161
}

locBitDW_table = {
    "Bowser in the Dark World Red Coins": 6464105,
    "Bowser in the Dark World Key": 6464178,
    "Bowser in the Dark World 1Up Block on Tower": 6464236,
    "Bowser in the Dark World 1Up Block near Goombas": 6464237
}

locTotWC_table = {
    "Tower of the Wing Cap Switch": 6464181,
    "Tower of the Wing Cap Red Coins": 6464140
}

locCotMC_table = {
    "Cavern of the Metal Cap Switch": 6464182,
    "Cavern of the Metal Cap Red Coins": 6464133,
    "Cavern of the Metal Cap 1Up Block": 6464241
}

locVCutM_table = {
    "Vanish Cap Under the Moat Switch": 6464183,
    "Vanish Cap Under the Moat Red Coins": 6464147,
    "Vanish Cap Under the Moat 1Up Block": 6464242
}

locBitFS_table = {
    "Bowser in the Fire Sea Red Coins": 6464112,
    "Bowser in the Fire Sea Key": 6464179,
    "Bowser in the Fire Sea 1Up Block Swaying Stairs": 6464238,
    "Bowser in the Fire Sea 1Up Block Near Poles": 6464239
}

locWMotR_table = {
    "Wing Mario Over the Rainbow Red Coins": 6464154,
    "Wing Mario Over the Rainbow 1Up Block": 6464243
}

locBitS_table = {
    "Bowser in the Sky Red Coins": 6464119,
    "Bowser in the Sky 1Up Block": 6464240
}

#Secret Stars found inside the Castle
locSS_table = {
    "Toad (Basement)": 6464168,
    "Toad (Second Floor)": 6464169,
    "Toad (Third Floor)": 6464170,
    "MIPS 1": 6464171,
    "MIPS 2": 6464172
}

# Correspond to 6464000 + course index * 7 + star index, then secret stars, then keys, then 100 Coin Stars
location_table = {**locBoB_table,**locWhomp_table,**locJRB_table,**locCCM_table,**locBBH_table, \
                  **locHMC_table,**locLLL_table,**locSSL_table,**locDDD_table,**locSL_table, \
                  **locWDW_table,**locTTM_table,**locTHI_table,**locTTC_table,**locRR_table, \
                  **loc100Coin_table,**locPSS_table,**locSA_table,**locBitDW_table,**locTotWC_table, \
                  **locCotMC_table, **locVCutM_table, **locBitFS_table, **locWMotR_table, **locBitS_table, \
                  **locSS_table}

# Coinsanity: "reach N coins inside a course" is check N of that course.
# Totals are the coin value of each vanilla course (yellow 1, red 2, blue 5).
coin_courses = [
    ("BoB", 1, 146), ("WF", 2, 141), ("JRB", 3, 104), ("CCM", 4, 154), ("BBH", 5, 151),
    ("HMC", 6, 134), ("LLL", 7, 133), ("SSL", 8, 136), ("DDD", 9, 106), ("SL", 10, 127),
    ("WDW", 11, 152), ("TTM", 12, 137), ("THI", 13, 191), ("TTC", 14, 128), ("RR", 15, 146),
    ("BitDW", 16, 80), ("BitFS", 17, 80), ("BitS", 18, 76), ("PSS", 19, 81), ("CotMC", 20, 47),
    ("TotWC", 21, 63), ("VCutM", 22, 27), ("WMotR", 23, 56), ("SA", 24, 56),
]


def coin_location_name(short: str, number: int) -> str:
    return f"{short}: Coin {number}"


coin_location_table = {
    coin_location_name(short, n): 6464000 + 1000 + course * 200 + n
    for short, course, total in coin_courses for n in range(1, total + 1)
}

MAX_ROMHACK_STARS = 200
MAX_ROMHACK_COINS = 150

romhack_star_table = {f"Romhack Star {n}": 6464000 + 10000 + n for n in range(1, MAX_ROMHACK_STARS + 1)}
romhack_coin_table = {
    f"Romhack Course {course}: Coin {n}": 6464000 + 20000 + course * 200 + n
    for course in range(1, 16) for n in range(1, MAX_ROMHACK_COINS + 1)
}

location_table.update(coin_location_table)
location_table.update(romhack_star_table)
location_table.update(romhack_coin_table)
