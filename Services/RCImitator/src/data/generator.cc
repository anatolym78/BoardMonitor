#include "generator.hh"

#include <cassert>
#include <random>
#include <set>

namespace radio {
namespace data {

std::vector<Parameter> ParameterGenerator::generate(int number) {
    // Excluded from random pool: Protocol, DataSource, DataDestination, BoardId
    assert(number < int(ParameterType::kTotal) - 4);

    std::random_device device;
    std::mt19937 gen(device());
    std::uniform_int_distribution dist(0, int(ParameterType::kTotal) - 1);

    std::set<int> used = {
        int(ParameterType::kProtocol),
        int(ParameterType::kDataSource),
        int(ParameterType::kDataDestination),
        int(ParameterType::kBoardId)
    };

    std::vector<Parameter> params;
    params.reserve(number + 1);

    {
        params.emplace_back(ParameterType::kBoardId);
        std::visit(randomizer_, params.back().data);
    }

    for (int i = 0; i < number; ++i) {
        int type = dist(gen);
        for (; used.contains(type); type = dist(gen)) {}
        used.insert(type);

        params.emplace_back(static_cast<ParameterType>(type));
        std::visit(randomizer_, params.back().data);
    }

    return params;
}

} // namespace data
} // namespace radio
