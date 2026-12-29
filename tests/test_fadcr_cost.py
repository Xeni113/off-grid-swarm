import unittest

from simulation.fadcr import FADCR_COST_WEIGHTS, normalized_fadcr_cost
from tools.run_fadcr_sim import simulate


class NormalizedFadcrCostTests(unittest.TestCase):
    def setUp(self):
        self.links = {(1, 0): (-60, 10), (2, 0): (-95, -8), (2, 1): (-70, 7),
                      (3, 2): (-70, 7), (3, 1): (-68, 8)}
        self.energy = {1: 0.9, 2: 0.3}

    def test_cost_is_normalized_and_alert_priority_penalizes_extra_hops(self):
        two_hop = normalized_fadcr_cost((3, 1, 0), self.links, self.energy, 0.0, 4)
        urgent_two_hop = normalized_fadcr_cost((3, 1, 0), self.links, self.energy, 1.0, 4)
        three_hop = normalized_fadcr_cost((3, 2, 1, 0), self.links, self.energy, 1.0, 4)
        self.assertGreaterEqual(two_hop, 0.0)
        self.assertLessEqual(three_hop, 1.0)
        self.assertGreater(urgent_two_hop, two_hop)
        self.assertEqual(sum(FADCR_COST_WEIGHTS.values()), 1.0)

    def test_rejects_missing_link_and_out_of_range_priority(self):
        with self.assertRaises(ValueError):
            normalized_fadcr_cost((3, 0), self.links, self.energy, 0.0)
        with self.assertRaises(ValueError):
            normalized_fadcr_cost((3, 1, 0), self.links, self.energy, 1.1)
        with self.assertRaises(ValueError):
            normalized_fadcr_cost((3, 1, 0), self.links, {1: 1.5}, 0.0)

    def test_seeded_benchmark_is_reproducible(self):
        self.assertEqual(simulate(trials=10, seed=7), simulate(trials=10, seed=7))


if __name__ == "__main__":
    unittest.main()
