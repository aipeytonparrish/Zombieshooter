"""Cold War bunker layout for create_coldwar_map.py (from the in-game floor map: ZSFloorMap -700 1950 -1550 3450 100 330).
Ground floor of the old hall: rooms in bands along X (-100..100, 300..500, 700..900, 1100..1300) joined by doorways; the
player starts by the entrance (1177, -206). The hall's spawns are only its far north rooms (behind walls); the rest of
the horde comes out of the south wing's spawn rooms (coldwar_wing.py). The hall's open south end (y -1250) is now the
junction with the wing, so nothing spawns there any more.
"""
PLAYER_START = (1177, -206, 120, 90)
SPAWNS = []   # every zombie comes from the wing's boarded rooms (an open hall spawn put them in plain view)   # open hall floor (y 1650 rooms are sealed vaults; (0, 550) sits inside the stair mesh)
CRATES = [(400, 150, 20, 0), (1200, 650, 20, 90), (800, 250, 20, 0)]
