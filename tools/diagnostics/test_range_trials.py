"""Check the personality matrix without starting a simulation."""
from collections import Counter
import unittest
import xml.etree.ElementTree as ET

from range_trials import PERSONALITIES, PROFILES, RANGES, scenario


class PersonalityTrials(unittest.TestCase):
    def test_seeded_matrix(self):
        for profile in PROFILES:
            counts = {role: Counter() for role in ('blue', 'gold')}
            for distance in RANGES:
                baseline, empty = scenario(distance, profile)
                self.assertEqual(empty, {})
                tree, settings = scenario(distance, profile, 17)
                repeated, same = scenario(distance, profile, 17)
                self.assertEqual(settings, same)
                self.assertEqual(ET.tostring(tree.getroot()), ET.tostring(repeated.getroot()))
                self.assertNotEqual(settings['blue_decision_seed'], settings['gold_decision_seed'])
                other = scenario(distance, profile, 83)[1]
                for role, pilot, original in zip(counts, tree.iter('expertPilot'), baseline.iter('expertPilot')):
                    name = settings[role+'_personality']
                    counts[role][name] += 1
                    decision = int(pilot.attrib.pop('decisionSeed'))
                    self.assertTrue(1 <= decision < 2**31)
                    self.assertEqual(decision, settings[role+'_decision_seed'])
                    self.assertNotEqual(decision, other[role+'_decision_seed'])
                    for field, (low, high) in zip(('commitment', 'caution'), PERSONALITIES[name]):
                        self.assertEqual(pilot.get(field), settings[role+'_'+field])
                        self.assertTrue(low <= float(pilot.get(field)) <= high)
                        pilot.set(field, original.get(field))
                # Only the explicitly sampled pilot attributes may vary.
                self.assertEqual(ET.tostring(tree.getroot()), ET.tostring(baseline.getroot()))
            for distribution in counts.values():
                self.assertEqual(distribution, dict.fromkeys(PERSONALITIES, 4))


if __name__ == '__main__':
    unittest.main()
