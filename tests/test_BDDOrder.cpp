#include "../include/BDDOrder.h"
#include "../include/BDDEngine.h"
#include <iostream>
#include <sstream>

int passed = 0;
int failed = 0;

void check(bool ok, const std::string &name)
{
    if (ok)
        passed++;
    else
    {
        failed++;
        std::cout << "FAILED: " << name << '\n';
    }
}

// Check whether an invalid order is rejected
bool rejected(const std::string &text, const char *order)
{
    VarTable vars;
    Expression expression;

    try
    {
        parseBDDExpression(text, vars, expression, order);
        return false;
    }
    catch (const std::invalid_argument &)
    {
        return true;
    }
}

// Test different orders of AB+CD
void checkFourVariables(const char *order,
                        const std::string &names,
                        int expectedSize)
{
    VarTable vars;
    Expression expression;

    parseBDDExpression("AB+CD", vars, expression, order);

    BDDEngine engine(vars.size());

    int root = engine.fromExpression(expression);

    check(engine.storage().countReachable(root) == expectedSize,
          names + " reachable nodes");

    check(engine.satCount(root) == 7,
          names + " has 7 satisfying assignments");

    // Check all 16 possible input combinations
    bool correct = true;

    for (int row = 0; row < 16; row++)
    {
        int reordered = 0;

        for (int i = 0; i < 4; i++)
        {
            if (vars.name(i) != names.substr(i, 1))
                correct = false;

            int shift = 3 - (names[i] - 'A');

            reordered = (reordered << 1)
                        | ((row >> shift) & 1);
        }

        bool expected =
            (row & 12) == 12 || (row & 3) == 3;

        if (engine.storage().evaluate(root, reordered)
            != expected)
            correct = false;
    }

    check(correct,
          names + " preserves AB+CD on every assignment");

    // Check the root label in the DOT file
    std::ostringstream dot;

    engine.writeDot(root, vars, dot);

    std::string label =
        "n" + std::to_string(root)
        + " [label=\"" + names[0] + "\"]";

    check(dot.str().find(label) != std::string::npos,
          names + " DOT has the correct root");
}

int main()
{
    // Valid orders
    checkFourVariables(nullptr, "ABCD", 6);

    checkFourVariables("A,C,B,D", "ACBD", 8);

    checkFourVariables(" D, C, B, A ", "DCBA", 6);

    // Invalid orders
    check(rejected("AB+C", "A,B"),
          "missing variable");

    check(rejected("AB+C", "A,B,B"),
          "duplicate variable");

    check(rejected("AB+C", "A,B,Z"),
          "unknown variable");

    check(rejected("AB+C", "A,,B,C"),
          "empty name");

    check(rejected("AB+C", "A,B,C,"),
          "trailing comma");

    check(rejected("AB+C", ""),
          "empty order");

    check(rejected("AB+", "A,B"),
          "invalid expression");

    check(rejected("1", "A"),
          "cannot add a variable to a constant");

    check(rejected("ABCDEFGHIJKLMNOPQRSTUVWXYZx1x2x3x4x5",
                   nullptr),
          "31 variables");

    // Test the ordering experiment
    std::ostringstream table;

    runOrderExperiment(15, table);

    std::istringstream rows(table.str());

    std::string header;
    std::getline(rows, header);

    for (int n = 1; n <= 15; n++)
    {
        int pairs, interleaved, grouped, sifted;
        double time1, time2;

        check(
            (rows >> pairs >> interleaved >> grouped >> sifted
                  >> time1 >> time2)
            && pairs == n
            && interleaved == 2 * n + 2
            && grouped == (1 << (n + 1))
            && sifted == interleaved
            && time1 >= 0
            && time2 >= 0,
            "experiment for n=" + std::to_string(n)
        );
    }

    std::string extra;

    check(!(rows >> extra),
          "experiment ends at 15");

    // Invalid experiment limits
    for (int limit : {0, 16})
    {
        bool threw = false;

        try
        {
            runOrderExperiment(limit, table);
        }
        catch (const std::invalid_argument &)
        {
            threw = true;
        }

        check(threw,
              "reject limit " + std::to_string(limit));
    }

    std::cout << passed << " passed, "
              << failed << " failed\n";

    return failed == 0 ? 0 : 1;
}