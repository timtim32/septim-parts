#include "Check.h"

TEST_CASE("check: values and conditions")
{
    CHECK(true);
    CHECK_EQ(2 + 2, 4);
    CHECK_EQ(check::Values(1, "one"), std::string("1 and one"));
}

TEST_CASE("check: each value is worked out once")
{
    int left = 0, right = 0;
    CHECK_EQ(++left, ++right);
    CHECK(left == 1 && right == 1);
}

TEST_CASE("check: require lets a passing test go on")
{
    bool reached = false;
    REQUIRE(true);
    reached = true;
    CHECK(reached);
}
