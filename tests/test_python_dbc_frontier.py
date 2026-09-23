"""DBC frontier bindings; run with the rebuilt extension on PYTHONPATH."""
import unittest

import knotoID_cpp as kn


class DBCFrontierBindingTest(unittest.TestCase):
    gauss = [1, 2, 3, -3, -2, -1, -4, -5, -6, 4, 5, 6]
    signs = [-1, 1, -1, -1, 1, -1]
    outer = [1, 5]

    def expected(self):
        return kn.Polynomial("-A^8*v + A^4*v^3 - 2*A^4*v", ["A", "v"])

    def test_raw_gauss_frontier_and_auto_match_reference(self):
        expected = self.expected()
        for method in ("default", "frontier", "auto"):
            with self.subTest(method=method):
                result = kn.double_branched_cover_polynomial(
                    self.gauss, self.signs, self.outer, method=method)
                self.assertEqual(result, expected)

    def test_planar_diagram_overload_uses_frontier(self):
        extended_gauss = (
            "1 2 3 -3 -2 -1 -4 -5 -6 4 5 6 -+--+- 1 5"
        )
        diagram = kn.PlanarDiagram(True)
        diagram.load_from_string_extended_gauss_code(extended_gauss, False)
        self.assertEqual(
            kn.double_branched_cover_polynomial(diagram, method="frontier"),
            self.expected(),
        )

    def test_lift_exposes_boundary_regions(self):
        lift = kn.double_branched_cover_lift(self.gauss, self.signs, self.outer)
        self.assertGreaterEqual(lift.outside_region, 0)
        self.assertGreaterEqual(lift.inside_region, 0)
        self.assertNotEqual(lift.outside_region, lift.inside_region)

    def test_unknown_method_raises_python_exception(self):
        with self.assertRaisesRegex(ValueError, "Unknown double-branched-cover"):
            kn.double_branched_cover_polynomial(
                self.gauss, self.signs, self.outer, method="not-a-method")

    def test_trivial_knotoid_is_v(self):
        result = kn.double_branched_cover_polynomial([], [], [0], method="frontier")
        self.assertEqual(result, kn.Polynomial("v", ["A", "v"]))


if __name__ == "__main__":
    unittest.main()
