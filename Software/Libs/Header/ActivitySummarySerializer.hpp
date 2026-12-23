/**
 ******************************************************************************
 * @file    ActivitySummarySerializer.hpp
 * @date    08-04-2025
 * @author  Denys Saienko <denys.saienko@droid-technologies.com>
 * @brief   Serializes/Deserializes summary data to a file.
 ******************************************************************************
 *
 * The serialized format follows this structure:
 *
 * @code{.json}
 * {
 *     "utc":1744163530, "time":3600, "distance":0, "speed_max":0,
 *     "hr_max":181, "hr_avg":142,
 *     "shifts":18, "ice_time":1020, "longest_shift":82, "avg_shift":56,
 *     "falls":2, "hits":5, "avg_recovery":31, "max_shift_hr":181,
 *     "period_count":3,
 *     "periods":[
 *         {"dur":1200,"shifts":6,"ice":340}, ...
 *     ]
 * }
 * @endcode
 *
 ******************************************************************************
 */

#ifndef ACTIVITY_SUMMARY_SERIALIZER_HPP
#define ACTIVITY_SUMMARY_SERIALIZER_HPP

#include "SDK/Kernel/Kernel.hpp"

#include "ActivitySummary.hpp"

 /**
  * @class ActivitySummarySerializer
  * @brief Serializes/Deserializes summary data to a file.
  */
class ActivitySummarySerializer {

public:

    /**
     * @brief Constructor.
     * @param kernel: Reference to the kernel interface.
     * @param pathToFile: Path to the summary file.
     */
    ActivitySummarySerializer(const SDK::Kernel& kernel, const char* pathToFile);

    /**
     * @brief Destructor.
     */
    virtual ~ActivitySummarySerializer() = default;

    /**
     * @brief Save summary.
     * @param summary: Reference to the Summary structure.
     * @return True if summary saved successfully.
     */
    bool save(const ActivitySummary& summary);

    /**
     * @brief Save summary.
     * @param summary: Reference to load the Summary structure.
     * @return True if summary read successfully.
     */
    bool load(ActivitySummary& summary);

private:
    /// A constant reference to an Kernel object.
    const SDK::Kernel& mKernel;

    /// Path to summary file
    const char* mPath = nullptr;
};

#endif // ACTIVITY_SUMMARY_SERIALIZER_HPP
