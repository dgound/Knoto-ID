"""Run with python/ and the rebuilt extension directory on PYTHONPATH."""
import unittest
from pathlib import Path
from unittest.mock import patch
import numpy as np
from KnotoID import KnotoID
import knotoID_cpp as kn


class PassMovesTests(unittest.TestCase):
    planar_code = "-1 2 3 -4 -5 -6 7 5 8 1 -3 4 -8 6 -7 -2 -+---++- 0 3 9 10 12"

    def diagram(self, planar=True):
        diagram = kn.PlanarDiagram(planar)
        diagram.load_from_string_extended_gauss_code(self.planar_code, False)
        return diagram

    def test_dbc_domain_and_curl_exteriors(self):
        closed = kn.PlanarDiagram(True)
        closed.load_from_string_extended_gauss_code("-1 2 -3 1 -2 3 --- 1 3 5", True)
        sphere = kn.PlanarDiagram(False)
        sphere.load_from_string_extended_gauss_code("empty_diagram", False)
        for passes in (False, True):
            for invalid in (closed, sphere):
                with self.assertRaisesRegex(ValueError, "open planar"):
                    kn.double_branched_cover_polynomial(invalid, pass_moves=passes)
            for code, expected in (("empty_diagram", "v"), ("-1 1 - 0 1 2", "v"),
                                   ("-1 1 - 1", "-2*A^4*v+A^4*v^3-A^8*v")):
                diagram = kn.PlanarDiagram(True)
                diagram.load_from_string_extended_gauss_code(code, False)
                result = kn.double_branched_cover_polynomial(
                    diagram, method="frontier", pass_moves=passes)
                self.assertEqual(result, kn.Polynomial(expected, ["A", "v"]))

    def test_cyclic_constructor(self):
        self.assertEqual(KnotoID(cyclic=True).nb_projections, 1)
        for options, method in (({}, "open"), ({"cyclic": True}, "direct"),
                                ({"closure_method": "direct"}, "direct"),
                                ({"cyclic": True, "closure_method": "rays"}, "rays")):
            analyzer = KnotoID(nb_projections=1, seed=1, **options)
            self.assertEqual(analyzer.closure_method, method)
            self.assertEqual(analyzer.flag_cyclic, method != "open")
        with self.assertRaisesRegex(ValueError, "cyclic=True"):
            KnotoID(cyclic=True, closure_method="open", nb_projections=1)

    def test_guard_selects_improvement_and_dbc_does_not_mutate(self):
        diagram = self.diagram()
        original = diagram.to_pd_code()
        for method in ('frontier', 'recursive-simplify'):
            self.assertEqual(
                kn.double_branched_cover_polynomial(diagram, method=method, pass_moves=True),
                kn.double_branched_cover_polynomial(diagram, method=method))
            self.assertEqual(diagram.to_pd_code(), original)
        choice = diagram.simplify_with_frontier_selection(
            max_nb_random_moves_III=0, double_branched_cover=True)
        self.assertTrue(choice.kept_candidate)
        self.assertLess(choice.candidate.max_boundary, choice.baseline.max_boundary)
        self.assertLess(choice.candidate.log_work, choice.baseline.log_work)
        self.assertEqual(diagram.get_nb_crossings(True), 0)

    def test_guard_rejects_invalid_topology_and_limits(self):
        with self.assertRaisesRegex(ValueError, 'open planar'):
            self.diagram(False).simplify_with_frontier_selection(double_branched_cover=True)
        with self.assertRaisesRegex(ValueError, 'open planar'):
            kn.double_branched_cover_polynomial(self.diagram(False), pass_moves=True)
        with self.assertRaisesRegex(ValueError, 'non-negative'):
            self.diagram().simplify_with_frontier_selection(-1)

    def test_selection_and_rng_match_baseline_when_candidate_rejected(self):
        points = np.loadtxt(Path(__file__).parent / 'pass_runtime_inputs/curve-32-2.xyz')
        for planar in (False, True):
            polygon = kn.Polygon(points, False)
            polygon.simplify_polygon(.23, .47, 1.)
            baseline = polygon.get_planar_diagram(.23, .47, 1., planar)
            selected = polygon.get_planar_diagram(.23, .47, 1., planar)
            kn.set_seed(1)
            baseline.simplify()
            baseline.simplify_with_random_reidemeister_moves_III(100000, 2000)
            baseline.simplify()
            follow_baseline = self.diagram(planar)
            follow_baseline.simplify_with_random_reidemeister_moves_III(30, 20)
            kn.set_seed(1)
            choice = selected.simplify_with_frontier_selection()
            follow_selected = self.diagram(planar)
            follow_selected.simplify_with_random_reidemeister_moves_III(30, 20)
            self.assertFalse(choice.kept_candidate)
            self.assertEqual(selected.to_pd_code(), baseline.to_pd_code())
            self.assertEqual(follow_selected.to_pd_code(), follow_baseline.to_pd_code())

    def test_high_level_curve_options(self):
        points = np.loadtxt(Path(__file__).parent / 'pass_runtime_inputs/curve-32-1.xyz')
        for planar, closure in ((False, 'open'), (True, 'open'), (False, 'rays')):
            analyzer = KnotoID(planar=planar, closure_method=closure, seed=1,
                              projections_list='precomputed',
                              precomputed_projections=np.array([[.23, .47, 1., 1.]]))
            reference = analyzer.analyze_curve(points, jones_method='frontier', timeout=20)
            for method in ('frontier', 'recursive-simplify'):
                kn.set_seed(1)
                result = analyzer.analyze_curve(points, jones_method=method, pass_moves=True, timeout=20)
                self.assertTrue(result.equals(reference))
                self.assertNotIn('TIMEOUT', result['Polynomial'].tolist())
            with patch.object(kn.PlanarDiagram, 'simplify_with_frontier_selection',
                              side_effect=AssertionError('simplification must be disabled')):
                analyzer.analyze_curve(points, pass_moves=True, simplify_diagram=False,
                                       jones_method='frontier', timeout=20)

    def test_adaptive_arrow_candidates(self):
        points = np.loadtxt(Path(__file__).parent / 'pass_runtime_inputs/curve-32-2.xyz')
        for planar in (False, True):
            polygon = kn.Polygon(points, False)
            polygon.simplify_polygon(.23, .47, 1.)
            diagram = polygon.get_planar_diagram(.23, .47, 1., planar)
            kn.set_seed(1)
            actual = diagram.evaluate_with_pass_moves(100000, 2000, True, 'auto', 10)
            direct = kn.PolynomialInvariant(diagram, planar, True)
            direct.set_timeout(10)
            self.assertEqual(actual, direct.get_polynomial_recursive('frontier', True))
            analyzer = KnotoID(planar=planar, arrow_polynomial=True, closure_method='open',
                               seed=1, projections_list='precomputed',
                               precomputed_projections=np.array([[.23, .47, 1., 1.]]))
            reference = analyzer.analyze_curve(points, jones_method='frontier', timeout=10)
            self.assertNotIn('TIMEOUT', reference['Polynomial'].tolist())
            for method in ('auto', 'frontier'):
                kn.set_seed(1)
                result = analyzer.analyze_curve(points, jones_method=method,
                                                pass_moves=True, timeout=10)
                self.assertTrue(reference.equals(result))
        with self.assertRaises(ValueError):
            self.diagram().evaluate_with_pass_moves(1, 1, True, 'recursive')
        with self.assertRaises(ValueError):
            self.diagram().evaluate_with_pass_moves(1, 1, True, timeout=-1)

    def test_late_pass_frontier_regressions(self):
        for name, dbc in [('32-2', True), ('60-0', False)]:
            kn.set_seed(1)
            points = np.loadtxt(Path(__file__).parent / f'pass_runtime_inputs/curve-{name}.xyz')
            polygon = kn.Polygon(points, not dbc)
            polygon.simplify_polygon(.23, .47, 1.)
            baseline = polygon.get_planar_diagram(.23, .47, 1., dbc)
            selected = polygon.get_planar_diagram(.23, .47, 1., dbc)
            kn.set_seed(1)
            baseline.simplify()
            baseline.simplify_with_random_reidemeister_moves_III(100000, 2000)
            baseline.simplify()
            kn.set_seed(1)
            choice = selected.simplify_with_frontier_selection(double_branched_cover=dbc)
            self.assertTrue(choice.kept_candidate)
            self.assertLessEqual(choice.candidate.max_boundary, 16)
            self.assertLess(choice.candidate.log_work, choice.baseline.log_work)
            def polynomial(diagram):
                if dbc:
                    return kn.double_branched_cover_polynomial(diagram, method='frontier')
                return kn.PolynomialInvariant(diagram, False).get_polynomial_recursive('frontier')
            self.assertEqual(str(polynomial(selected)), str(polynomial(baseline)))

    def test_knotted_core_options(self):
        points = np.loadtxt(Path(__file__).parent / 'pass_runtime_inputs/curve-24-0.xyz')
        for planar in (False, True):
            analyzer = KnotoID(planar=planar, seed=1, projections_list='precomputed',
                              precomputed_projections=np.array([[.23, .47, 1., 1.]]))
            reference = analyzer.knotted_core(points, jones_method='frontier',
                                              max_nb_random_moves_III=0, timeout=20)[0]
            result = analyzer.knotted_core(points, jones_method='recursive-simplify',
                                            max_nb_random_moves_III=0, timeout=20,
                                            pass_moves=True)[0]
            self.assertTrue(result.equals(reference))

    def test_knoodle_backend_marker_and_closed_knot(self):
        self.assertIsInstance(kn.has_knoodle_backend, bool)
        points = np.loadtxt(Path(__file__).parent / 'knoodle_runtime_inputs/monotone-128.xyz')
        diagram = kn.Polygon(points, True).get_planar_diagram(.23, .47, 1., False)
        choice = diagram.simplify_with_frontier_selection(max_nb_random_moves_III=0)
        self.assertEqual(diagram.get_nb_crossings(True), 0)
        self.assertEqual(kn.PolynomialInvariant(diagram, False).get_polynomial_recursive('frontier'),
                         kn.Polynomial('1', ['A']))
        if kn.has_knoodle_backend:
            self.assertFalse(choice.baseline_evaluated)
            self.assertTrue(choice.kept_candidate)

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

    def test_planar_exterior_marker_crash_cases(self):
        fixtures = (
            ('chain_93.xyz', 1034193403,
             (-0.37236795004120277, 0.07641441922312955, 0.9249340226831881),
             '-A^(-16)+A^(-12)+A^(-4)'),
            ('chain_398.xyz', 2573540174,
             (-0.0679622364016421, 0.5525832317391631, -0.8306821933952779), '1'),
        )
        for filename, seed, direction, expected in fixtures:
            with self.subTest(curve=filename):
                points = np.loadtxt(Path(__file__).parent / 'input/exterior_marker' / filename)
                polygon = kn.Polygon(points, False)
                polygon.simplify_polygon(*direction)
                diagram = polygon.get_planar_diagram(*direction, True)
                kn.set_seed(seed)
                diagram.simplify_with_frontier_selection()
                result = kn.PolynomialInvariant(diagram, True, True).get_polynomial_recursive('frontier')
                self.assertEqual(str(result), str(kn.Polynomial(expected, ['A'])))


if __name__ == "__main__":
    unittest.main()
