#include "../include/BDDOrder.h"
#include "../include/BDDEngine.h"
#include <chrono>
#include <iomanip>
#include <stdexcept>

static void readOrder(const std::string &order,
                      const VarTable &used,
                      VarTable &vars)
{
    size_t start = 0;

    while (true)
    {
        size_t comma = order.find(',', start);

        std::string name = order.substr(start, comma - start);

        // Remove surrounding spaces
        size_t first = name.find_first_not_of(" \t");

        if (first == std::string::npos)
            throw std::invalid_argument("empty variable in -order");

        name = name.substr(first,
               name.find_last_not_of(" \t") - first + 1);

        // Check that the variable exists in the expression
        if (used.indexOf(name) == -1)
            throw std::invalid_argument(
                "unknown variable in -order: " + name);

        // Check for duplicates
        if (vars.indexOf(name) != -1)
            throw std::invalid_argument(
                "duplicate variable in -order: " + name);

        vars.add(name);

        if (comma == std::string::npos)
            break;

        start = comma + 1;
    }

    // Check for missing variables
    for (int i = 0; i < used.size(); i++)
    {
        if (vars.indexOf(used.name(i)) == -1)
            throw std::invalid_argument(
                "missing variable in -order: " + used.name(i));
    }
}

void parseBDDExpression(const std::string &text,
                        VarTable &vars,
                        Expression &expression,
                        const char *order)
{
    if (order)
    {
        VarTable used;

        // Discover the original variables
        if (!expression.parse(text, used))
            throw std::invalid_argument(expression.error());

        // Fill vars using the requested order
        readOrder(order, used, vars);
    }

    // Parse using the new variable IDs
    if (!expression.parse(text, vars))
        throw std::invalid_argument(expression.error());

    if (vars.size() > MAX_BDD_VARIABLES)
        throw std::invalid_argument(
            "number of variables must be at most "
            + std::to_string(MAX_BDD_VARIABLES));
}

struct BuildResult
{
    int nodes;
    int siftedNodes;
    double microseconds;
};

static BuildResult measureBuild(const std::string &text,
                                const char *order,
                                bool runSift)
{
    VarTable vars;
    Expression expression;

    parseBDDExpression(text, vars, expression, order);

    BDDEngine engine(vars.size());

    auto start = std::chrono::steady_clock::now();

    int root = engine.fromExpression(expression);

    auto end = std::chrono::steady_clock::now();

    std::chrono::duration<double, std::micro> elapsed =
        end - start;

    int originalNodes = engine.storage().countReachable(root);
    int siftedNodes = originalNodes;

    if (runSift)
    {
        engine.storage().ref(root);
        siftedNodes = engine.sift();
    }

    return {
        originalNodes,
        siftedNodes,
        elapsed.count()
    };
}

void runOrderExperiment(int maxPairs, std::ostream &out)
{
    if (maxPairs < 1 || maxPairs > MAX_PAIRS)
        throw std::invalid_argument(
            "order-exp expects a pair count from 1 to "
            + std::to_string(MAX_PAIRS));

    out << " n   Interleaved   Grouped   Sifted   Interleaved(us)"
        << "   Grouped(us)\n";

    std::string text, xs, ys;

    for (int n = 1; n <= maxPairs; n++)
    {
        std::string x = "x" + std::to_string(n);
        std::string y = "y" + std::to_string(n);

        if (n > 1)
        {
            text += "+";
            xs += ",";
            ys += ",";
        }

        text += x + y;

        xs += x;
        ys += y;

        std::string groupedOrder = xs + "," + ys;

        BuildResult interleaved =
            measureBuild(text, nullptr, false);

        BuildResult grouped =
            measureBuild(text, groupedOrder.c_str(), true);

        out << std::setw(2) << n
            << std::setw(14) << interleaved.nodes
            << std::setw(10) << grouped.nodes
            << std::setw(9) << grouped.siftedNodes
            << std::setw(18) << interleaved.microseconds
            << std::setw(14) << grouped.microseconds
            << '\n';
    }
}