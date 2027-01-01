"""Offline OSM street selection and lighting hints for the Hawaii pack.

Both cooks read the same roads.py public motor-road cache and matching PBF.
No names or airport IDs are used. Only the existing surface renderer defines
contact and the runtime airfield, water and elevation masks still apply.
"""
from collections import defaultdict
from math import floor
from pathlib import Path
import sys


def key(nodes):
    return min(nodes, nodes[::-1])  # cache may reverse a one-way street


class Hints:
    def __init__(self):
        self.terminals = defaultdict(list)
        self.lit = {}
        self.excluded = set()

    def terminal(self, lon, lat):
        # Index the neighboring cells too. In Hawaii, 0.02 degrees spans >2 km.
        i, j = floor(lon*50), floor(lat*50)
        for x in range(i-1, i+2):
            for y in range(j-1, j+2):
                self.terminals[x,y].append((lon,lat))

    def nearby(self, lon, lat):
        return any(((lon-x)*104000)**2 + ((lat-y)*110800)**2 <= 1600**2
                   for x,y in self.terminals.get((floor(lon*50),floor(lat*50)), ()))

    def select(self, ways):
        for way in ways:
            kind, _, name, _, _, surface, _, pts = way
            if surface in ('rock','fine_gravel','sand','grass','grass_paver'):
                continue
            if kind == 'service':
                if key(tuple(p[0] for p in pts)) in self.excluded:
                    continue
                if surface not in ('asphalt','concrete','paved','concrete:plates'):
                    if surface or not (name or any(self.nearby(x,y) for _,x,y in pts)):
                        continue
                # Use the existing narrow, unstriped visual street treatment.
                way = ['unclassified', *way[1:]]
            yield way

    def lighting(self, pts):
        return self.lit.get(key(tuple(p[0] for p in pts)))


def read_hints(path=Path('build/hawaii.osm.pbf')):
    sys.path[:0] = ['build/taxi-tools', 'deps/python']
    import osmium
    hints = Hints()

    class Survey(osmium.SimpleHandler):
        def way(self, w):
            tags = w.tags
            if tags.get('aeroway') == 'terminal' and len(w.nodes):
                points = [(p.lon,p.lat) for p in w.nodes]
                hints.terminal(*(sum(axis)/len(axis) for axis in zip(*points)))
            if not tags.get('highway'):
                return
            lit = tags.get('lit')
            excluded = tags.get('highway') == 'service' and (
                tags.get('service') in ('driveway','parking_aisle','drive-through','emergency_access')
                or tags.get('access') in ('customers','delivery','permit','private','no'))
            if excluded or lit in ('yes','24/7','no'):
                nodes = key(tuple(p.ref for p in w.nodes))
                if excluded:
                    hints.excluded.add(nodes)
                if lit:
                    hints.lit[nodes] = lit != 'no'

    Survey().apply_file(str(path),locations=True,idx='flex_mem')
    return hints
