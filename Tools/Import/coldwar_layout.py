"""Cold War bunker layout for create_coldwar_map.py (from the in-game floor map: ZSFloorMap -700 1950 -1550 3450 100 330).
Ground floor: rooms in bands along X (-100..100, 300..500, 700..900, 1100..1300) joined by doorways; the player starts
by the entrance (1177, -206). Zombies come out of the far rooms (high Y) and the west ends of each band.
"""
PLAYER_START = (1177, -206, 120, 90)
SPAWNS = [(0, -1250, 20), (0, 550, 20), (0, 1650, 20), (400, -1250, 20), (400, 1650, 20), (800, -1250, 20), (800, 1650, 20), (1200, 1650, 20), (1200, 950, 20), (400, 450, 20)]
CRATES = [(400, 150, 20, 0), (1200, 650, 20, 90), (800, 250, 20, 0)]
