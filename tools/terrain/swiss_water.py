"""Extract open water polygons, preserving multipolygon holes, for the Swiss DEM."""
from pathlib import Path
import sys

sys.path[:0] = ["build/taxi-tools", "deps/python"]
import osmium


def water():
    return osmium.filter.TagFilter(("natural", "water"), ("waterway", "riverbank"),
                                   ("landuse", "reservoir"), ("water", "reservoir"))


def extract(source, target):
    areas = (osmium.FileProcessor(str(source)).with_locations("flex_mem")
             .with_areas(water()).with_filter(osmium.filter.EntityFilter(osmium.osm.AREA))
             .with_filter(water()))
    geometry = osmium.geom.GeoJSONFactory()
    target.parent.mkdir(exist_ok=True, parents=True)
    temporary = target.with_suffix(".tmp")
    count = 0
    with temporary.open("w", encoding="utf8") as out:
        out.write('{"type":"FeatureCollection","features":[')
        for area in areas:
            if area.tags.get("intermittent") == "yes" or area.tags.get("covered") == "yes":
                continue
            try:
                shape = geometry.create_multipolygon(area)
            except (RuntimeError, osmium.InvalidLocationError) as error:
                print("Skipping invalid water polygon", area.id, error)
                continue
            if count:
                out.write(",")
            out.write('\n{"type":"Feature","properties":{},"geometry":' + shape + '}')
            count += 1
        out.write("]}\n")
    if not count:
        raise ValueError("No Swiss water bodies")
    temporary.replace(target)
    print(count, "water polygons", target)


if __name__ == "__main__":
    extract(Path("build/switzerland.osm.pbf"), Path("build/swiss-dem/water.geojson"))
