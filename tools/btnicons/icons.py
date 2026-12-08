"""The button icons drawn here (the Xbox letters in the game's 8 x 8 font cells), and the mapping by position Genesis ->
PlayStation / Xbox (the port's default controller map: Genesis A = west face, B = south, C = east, Start = Options / Menu).
The PlayStation pieces and the Xbox replay panel and option discs are pieces/*.png."""

G = {
    # Xbox letters, in the game font's weight (2 px strokes)
    'xA': ["..###..", ".##.##.", "##...##", "##...##", "#######", "##...##", "##...##"],
    'xB': ["######.", ".##..##", ".##..##", ".#####.", ".##..##", ".##..##", "######."],
    'xX': ["##...##", "##...##", ".##.##.", "..###..", ".##.##.", "##...##", "##...##"],
    'xY': ["##...##", "##...##", ".##.##.", "..###..", "..###..", "..###..", "..###.."],
    'xMENU': [".#####.", "#.###.#", "#.....#", "#.###.#", "#.....#", "#.###.#", ".#####."],
    # PlayStation shapes
    'pSQ': ["#######", "#.....#", "#.....#", "#.....#", "#.....#", "#.....#", "#######"],
    'pX': ["##...##", ".##.##.", "..###..", "...#...", "..###..", ".##.##.", "##...##"],
    'pO': ["..###..", ".#...#.", "#.....#", "#.....#", "#.....#", ".#...#.", "..###.."],
    'pTRI': ["...#...", "..#.#..", "..#.#..", ".#...#.", ".#...#.", "#.....#", "#######"],
    'pOPT': [".......", "#######", ".......", "#######", ".......", "#######", "......."],
    # Genesis (the cartridge's own letters stay as they are; these are for new places)
    'gA': ["..###..", ".##.##.", "##...##", "##...##", "#######", "##...##", "##...##"],
    'gB': ["######.", ".##..##", ".##..##", ".#####.", ".##..##", ".##..##", "######."],
    'gC': [".#####.", "##...##", "##.....", "##.....", "##.....", "##...##", ".#####."],
    'gSTART': ["#######", "#.....#", "#.###.#", "#.....#", "#.###.#", "#.....#", "#######"],
}

XCOL = {'xA': (96, 196, 64), 'xB': (236, 64, 64), 'xX': (48, 136, 244), 'xY': (250, 204, 32), 'xMENU': (238, 238, 238)}
PCOL = {'pSQ': (240, 136, 204), 'pX': (136, 176, 250), 'pO': (250, 96, 96), 'pTRI': (64, 212, 176), 'pOPT': (238, 238, 238)}

# by function (the Genesis button the game reads), each set's glyph
MAP = {
    'A': {'gen': 'gA', 'ps': 'pSQ', 'xb': 'xX'},
    'B': {'gen': 'gB', 'ps': 'pX', 'xb': 'xA'},
    'C': {'gen': 'gC', 'ps': 'pO', 'xb': 'xB'},
    'START': {'gen': 'gSTART', 'ps': 'pOPT', 'xb': 'pOPT'},
}


def colour(name, fallback):
    return XCOL.get(name) or PCOL.get(name) or fallback


def put(px, x, y, name, col):
    for j, row in enumerate(G[name]):
        for i, ch in enumerate(row):
            if ch == '#':
                px[x + i, y + j] = col
