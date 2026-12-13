// Replay selected diagrams without the candidate scheduler or the lift cache.
// The diagnostic build uses dense exact coefficients and full-width keys.
#include "DoubleBranchedCover.hh"
#include "PolynomialInvariant.hh"
#include <iostream>
#include <sstream>

int main() {
    std::string line;
    while (std::getline(std::cin, line)) {
        std::istringstream input(line);
        std::string mode, code;
        std::getline(input, mode, '\t');
        std::getline(input, code);
        if (mode != "planar" && mode != "sphere" && mode != "dbc") return 2;
        PlanarDiagram diagram(mode != "sphere");
        diagram.load_from_string_extended_gauss_code(code, false);
        if (!diagram.check() || diagram.is_cyclic()) return 3;
        try {
            Polynomial value;
            if (mode == "dbc")
                value = double_branched_cover_polynomial(diagram, 5, "frontier");
            else {
                PolynomialInvariant engine(diagram, mode == "planar", true);
                engine.set_timeout(5);
                value = engine.get_polynomial_recursive("frontier", true);
            }
            std::cout << "ok\t" << value.to_string() << std::endl;
        } catch (const FrontierLimit&) {
            std::cout << "limit\t" << std::endl;
        } catch (const std::runtime_error& error) {
            if (std::string(error.what()).find("Timeout.") == std::string::npos) throw;
            std::cout << "timeout\t" << std::endl;
        }
    }
}
