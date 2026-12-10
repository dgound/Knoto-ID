"""Run with the freshly built knotoID_cpp on PYTHONPATH."""
import unittest
import knotoID_cpp as kn

class RecursiveSimplifyTests(unittest.TestCase):
    def test_reuse_and_branch_statistics(self):
        for planar, code in [(False, '-1 -2 -3 4 2 -5 6 1 5 3 -4 -6 ++----'),
                             (True, '-1 2 3 -4 -5 -6 7 5 8 1 -3 4 -8 6 -7 -2 -+---++- 0 3 9 10 12')]:
            diagram=kn.PlanarDiagram(planar)
            diagram.load_from_string_extended_gauss_code(code,False)
            engine=kn.PolynomialInvariant(diagram,planar,False)
            engine.set_timeout(10)
            expected=str(engine.get_polynomial_recursive('frontier',True))
            self.assertEqual(str(engine.get_polynomial_recursive('recursive-simplify',True)),expected)
            stats=engine.get_recursive_statistics()
            self.assertGreater(stats.nodes,0)
            self.assertGreater(stats.leaves,0)
            self.assertEqual(str(engine.get_polynomial_recursive('default',True)),expected)
            if planar:
                self.assertEqual(str(kn.double_branched_cover_polynomial(diagram,method='recursive-simplify')),
                                 str(kn.double_branched_cover_polynomial(diagram,method='frontier')))
                diagram.simplify_with_pass_moves()
                self.assertEqual(str(kn.double_branched_cover_polynomial(diagram,method='recursive-simplify')),
                                 str(kn.Polynomial('v',['A','v'])))

if __name__=='__main__':unittest.main()
