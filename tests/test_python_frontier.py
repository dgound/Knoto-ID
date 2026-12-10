"""Run with python/ and the rebuilt extension directory on PYTHONPATH."""
import importlib
import unittest
from unittest.mock import patch

import numpy as np
import knotoID_cpp as kn
from KnotoID import KnotoID


class PythonFrontierTest(unittest.TestCase):
    def test_low_level_exact_engine(self):
        diagram = kn.PlanarDiagram(False)
        diagram.load_from_pd_code([[0, 3, 1, 4], [2, 5, 3, 0], [4, 1, 5, 2]])
        engine = kn.PolynomialInvariant(diagram, False)
        result = engine.get_polynomial_recursive('frontier', True).to_string()
        self.assertEqual(result, engine.get_polynomial_recursive('verify', True).to_string())
        engine.set_frontier_limits(1, 1)
        with self.assertRaises(RuntimeError):
            engine.get_polynomial_recursive('frontier', True)
        self.assertEqual(result, engine.get_polynomial_recursive('auto', True).to_string())

    def test_planar_loop_arrow_frontier(self):
        diagram = kn.PlanarDiagram(True)
        diagram.load_from_string_extended_gauss_code(
            "1 2 3 -4 -5 -6 -1 -2 -3 4 5 6 -+--+- 2 8", False)
        engine = kn.PolynomialInvariant(diagram, True, True)
        self.assertEqual(
            engine.get_polynomial_recursive('default', True),
            engine.get_polynomial_recursive('frontier', True),
        )

    def setUp(self):
        self.analyzer = KnotoID(
            projections_list='precomputed',
            precomputed_projections=np.array([[0.23, 0.47, 1., 1.]]),
            closure_method='direct', seed=42)
        t = np.linspace(0, 2 * np.pi, 40, endpoint=False)
        self.points = np.column_stack(((2 + np.cos(3*t))*np.cos(2*t),
                                       (2 + np.cos(3*t))*np.sin(2*t), np.sin(3*t)))

    def analyze(self, method):
        return self.analyzer.analyze_curve(
            self.points, reduction_3d=False, simplify_diagram=False,
            timeout=10, jones_method=method)

    def test_curve_method_selection(self):
        reference = self.analyze('recursive-verify')
        self.assertNotIn(reference.iloc[0]['Polynomial'], ('TIMEOUT', 'Failed Projection', '+ 1'))
        for method in ('frontier', 'auto', 'recursive', 'recursive-simplify'):
            self.assertTrue(reference.equals(self.analyze(method)))

    def test_invalid_method(self):
        with self.assertRaises(ValueError):
            self.analyze('unknown')

    def test_frontier_errors_are_not_timeouts(self):
        module = importlib.import_module('KnotoID.knotoID')
        with patch.object(module.kn, 'PolynomialInvariant') as factory:
            factory.return_value.get_polynomial_recursive.side_effect = RuntimeError('Frontier state budget exceeded')
            with self.assertRaisesRegex(RuntimeError, 'state budget'):
                self.analyze('frontier')
            factory.return_value.get_polynomial_recursive.side_effect = RuntimeError('PolynomialInvariant: Timeout.')
            self.assertEqual(self.analyze('frontier').iloc[0]['Polynomial'], 'TIMEOUT')


if __name__ == '__main__':
    unittest.main()
