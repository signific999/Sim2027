"""Finish a fresh Swiss city and bridge cook in an independent staging tree.

Run from the repository root. Keep the initial RDS1 deck files with the
baseline for comparisons. The final tree only contains changed road assets
and their matching fixtures. No live files or OSM caches are updated.
"""
from pathlib import Path
import argparse
import shutil
import subprocess
import sys


def finish(source, reports, work):
    if source.resolve().is_relative_to(work.resolve()):
        raise ValueError('Keep the baseline outside the output tree')
    work.mkdir(parents=True, exist_ok=False)
    local, approach, final = (work/k for k in ('local','approach','final'))

    def run(tool, *args):
        subprocess.run([sys.executable, Path(__file__).with_name(tool), *args], check=True)

    run('swiss_local_grades.py','--source',source,'--dest',local)
    run('swiss_approach_fit.py','--source',local,'--dest',approach,'--reports',reports)
    shutil.copytree(approach/'swiss',final/'swiss')
    run('swiss_road_banks.py','--source',approach,'--dest',final)
    run('swiss_quay.py','--source',approach,'--dest',final)
    print('Staged Swiss road packs in',final)


if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--source',type=Path,required=True)
    parser.add_argument('--reports',type=Path,default=Path('build/swiss-cities'))
    parser.add_argument('--work',type=Path,required=True)
    args=parser.parse_args()
    finish(args.source,args.reports,args.work)
