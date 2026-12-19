#include <catch2/catch_test_macros.hpp>

#include "slic3r/GUI/OtherUnits.hpp"

using namespace Slic3r::GUI;

TEST_CASE("A hovered value is written in the unit system not shown", "[OtherUnits]")
{
    SECTION("lengths shown in millimetres go to inches, to a thousandth up to 100 in")
    {
        CHECK(other_units_text(25.4, Quantity::Length, false) == "1.000 in");
        CHECK(other_units_text(125., Quantity::Length, false) == "4.921 in");
        CHECK(other_units_text(3048., Quantity::Length, false) == "120.00 in");
    }
    SECTION("lengths shown in inches go to millimetres, or to metres past a metre")
    {
        CHECK(other_units_text(25.4, Quantity::Length, true) == "25.40 mm");
        CHECK(other_units_text(2500., Quantity::Length, true) == "2.50 m");
    }
    SECTION("volumes and weights")
    {
        CHECK(other_units_text(16387.064, Quantity::Volume, false) == u8"1.000 in³");
        CHECK(other_units_text(15625., Quantity::Volume, true) == u8"15625.00 mm³");
        CHECK(other_units_text(28.34952, Quantity::Weight, false) == "1.00 oz");
        CHECK(other_units_text(12.5, Quantity::Weight, true) == "12.50 g");
    }
}
