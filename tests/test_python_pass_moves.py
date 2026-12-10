"""Run with a freshly built knotoID_cpp on PYTHONPATH."""
import unittest
import knotoID_cpp as kn


class PassMovesTests(unittest.TestCase):
    def test_spherical_pass_and_exhaustive_order(self):
        diagram = kn.PlanarDiagram(False)
        diagram.load_from_string_extended_gauss_code(
            "-1 -2 -3 4 2 -5 6 1 5 3 -4 -6 ++----", False)
        before = kn.PolynomialInvariant(diagram, False, False).get_polynomial_recursive("frontier")
        self.assertGreater(diagram.simplify_with_pass_moves(), 0)
        self.assertEqual(diagram.get_nb_crossings(True), 5)
        after = kn.PolynomialInvariant(diagram, False, False).get_polynomial_simple()
        self.assertEqual(str(before), str(after))
        self.assertEqual(diagram.simplify_with_pass_moves(), 0)

    def test_planar_pass_before_dbc(self):
        diagram = kn.PlanarDiagram(True)
        diagram.load_from_string_extended_gauss_code(
            "-1 2 3 -4 -5 -6 7 5 8 1 -3 4 -8 6 -7 -2 -+---++- 0 3 9 10 12", False)
        before = kn.double_branched_cover_polynomial(diagram, method="frontier")
        self.assertGreater(diagram.simplify_with_pass_moves(), 0)
        self.assertEqual(diagram.get_nb_crossings(True), 0)
        after = kn.double_branched_cover_polynomial(diagram, method="frontier")
        self.assertEqual(str(before), str(after))
        self.assertEqual(str(after), str(kn.Polynomial("v", ["A", "v"])))


if __name__ == "__main__":
    unittest.main()
