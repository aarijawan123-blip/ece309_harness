#include "memory/context_builder.h"
#include "util/min_heap.h"

#include <utility>

ContextPlan select_context(const std::vector<ContextItem>& items,
                           std::size_t budget, std::size_t keep_recent) {
    ContextPlan plan;
    for (const auto& item : items) plan.total_tokens += item.tokens;

    std::vector<bool> keep(items.size(), true);
    if (plan.total_tokens > budget) {
        MinHeap<std::pair<int, std::size_t>> candidates;
        const std::size_t recent_start =
            keep_recent >= items.size() ? 0 : items.size() - keep_recent;
        for (std::size_t i = 0; i < recent_start; ++i) {
            if (items[i].role != Role::System && !items[i].pinned)
                candidates.push({drop_rank(items[i].role), i});
        }
        while (plan.total_tokens > budget && !candidates.empty()) {
            const std::size_t i = candidates.pop().second;
            keep[i] = false;
            plan.total_tokens -= items[i].tokens;
        }
    }
    // Keep the original conversation order after choosing what to drop.
    for (std::size_t i = 0; i < items.size(); ++i)
        if (keep[i]) plan.keep.push_back(i);
    plan.over_budget = plan.total_tokens > budget;
    return plan;
}
