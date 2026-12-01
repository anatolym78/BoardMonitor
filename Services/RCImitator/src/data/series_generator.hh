#pragma once

#include <vector>

#include "parameter.hh"
#include "series.hh"

namespace radio 
{
	namespace data
	{

		/**
		 * @brief The parameter list series generator
		 */
		class ParameterSeriesGenerator 
		{
		public:
			/**
			 * @brief Generate list of parameters with series data
			 * @param number Number of parameters
			 * @param elapsed_us Board clock value in us since start
			 * @param board_id Emulated board id (written to meta.boardId)
			 * @param board_count Total boards; phase step is 180°/board_count along GPS orbit
			 */
			static std::vector<Parameter> generate(
				int number,
				int64_t elapsed_us,
				int32_t board_id = 0,
				int board_count = 1);

		private:
			inline static Series series_;
		};

	} // namespace data
} // namespace radio
