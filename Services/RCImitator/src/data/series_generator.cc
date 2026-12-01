#include "series_generator.hh"

#include <cassert>
#include <random>
#include <set>

namespace radio 
{
    namespace data
    {
        std::vector<Parameter> ParameterSeriesGenerator::generate(
            int number,
            int64_t elapsed_us,
            int32_t board_id,
            int board_count)
        {
            // Excluded from random pool: Protocol, DataSource, DataDestination, BoardId
            assert(number < int(ParameterType::kTotal) - 4);

            if (board_count < 1)
            {
                board_count = 1;
            }

            // Phase step 180°/N along the GPS orbit (shared lat/lon period).
            // Δt = (π/N) / 2π * T = T / (2N)
            const int64_t phase_offset_us = (board_count > 1)
                ? static_cast<int64_t>(
                    (static_cast<double>(kEmulatorGpsOrbitPeriodUs) * board_id)
                    / (2.0 * board_count))
                : 0;

            series_.setElapsedUs(elapsed_us + phase_offset_us);
            series_.setBoardId(board_id);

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
                std::visit(series_, params.back().data);
            }

            for (int i = 0; i < number; ++i) 
            {
                int type = dist(gen);
                for (; used.contains(type); type = dist(gen)) {}
                used.insert(type);

                params.emplace_back(static_cast<ParameterType>(type));

                std::visit(series_, params.back().data);
            }

            return params;
        }

    } 
} 
