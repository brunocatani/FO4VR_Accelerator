#pragma once

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>

namespace accelerator::hooks
{
    enum class Manager4TailInputClass : std::uint8_t
    {
        kMask3Mode2,
        kMask3Mode3,
        kMask5Mode2,
        kMask5Mode3,
        kMask9Mode2,
        kMask9Mode3,
        kMaskFMode2,
        kMaskFMode3,
        kUnexpected
    };

    [[nodiscard]] constexpr Manager4TailInputClass classifyManager4TailInput(
        const std::uint32_t selectionMask, const std::uint8_t mode) noexcept
    {
        switch (selectionMask) {
        case 0x3:
            if (mode == 2) {
                return Manager4TailInputClass::kMask3Mode2;
            }
            if (mode == 3) {
                return Manager4TailInputClass::kMask3Mode3;
            }
            break;
        case 0x5:
            if (mode == 2) {
                return Manager4TailInputClass::kMask5Mode2;
            }
            if (mode == 3) {
                return Manager4TailInputClass::kMask5Mode3;
            }
            break;
        case 0x9:
            if (mode == 2) {
                return Manager4TailInputClass::kMask9Mode2;
            }
            if (mode == 3) {
                return Manager4TailInputClass::kMask9Mode3;
            }
            break;
        case 0xF:
            if (mode == 2) {
                return Manager4TailInputClass::kMaskFMode2;
            }
            if (mode == 3) {
                return Manager4TailInputClass::kMaskFMode3;
            }
            break;
        default:
            break;
        }
        return Manager4TailInputClass::kUnexpected;
    }

    // Tracks only wrapper-owned scalar state. Engine pointers never enter this
    // object. A fixed stack preserves nested synchronous invocations without
    // allocating in the primary-render hot path.
    class Manager4TailTracker
    {
    public:
        static constexpr std::size_t MAX_PARENT_DEPTH = 8;

        enum class ParentBeginResult : std::uint8_t
        {
            kTracked,
            kStackOverflow
        };

        enum class ChildCompletionResult : std::uint8_t
        {
            kNone,
            kFirstOuterChild,
            kMultipleOuterChildren,
            kDepthUnderflow
        };

        enum class ParentCompletionOutcome : std::uint8_t
        {
            kNoChild,
            kSample,
            kOverflowSuppressed,
            kInvalidMultipleChildren,
            kFrameMismatch,
            kTimestampRegression
        };

        struct ParentCompletion
        {
            ParentCompletionOutcome outcome{ ParentCompletionOutcome::kNoChild };
            std::chrono::steady_clock::time_point tailStart{};
            std::uint32_t selectionMask{};
            std::uint8_t mode{};
        };

        [[nodiscard]] ParentBeginResult beginParent(
            const std::uint32_t selectionMask, const std::uint8_t mode) noexcept
        {
            ++_parentDepth;
            if (_parentDepth > MAX_PARENT_DEPTH) {
                return ParentBeginResult::kStackOverflow;
            }

            auto& frame = _frames[_parentDepth - 1];
            frame = {};
            frame.selectionMask = selectionMask;
            frame.mode = mode;
            frame.baseChildDepth = _childDepth;
            frame.active = true;
            return ParentBeginResult::kTracked;
        }

        void beginChild() noexcept
        {
            ++_childDepth;
        }

        [[nodiscard]] ChildCompletionResult completeChild(
            const std::chrono::steady_clock::time_point tailStart) noexcept
        {
            if (_childDepth == 0) {
                return ChildCompletionResult::kDepthUnderflow;
            }
            --_childDepth;

            if (_parentDepth == 0 || _parentDepth > MAX_PARENT_DEPTH) {
                return ChildCompletionResult::kNone;
            }

            auto& frame = _frames[_parentDepth - 1];
            if (!frame.active || _childDepth != frame.baseChildDepth) {
                return ChildCompletionResult::kNone;
            }

            ++frame.outerChildCompletions;
            if (frame.outerChildCompletions == 1) {
                frame.tailStart = tailStart;
                frame.hasTailStart = true;
                return ChildCompletionResult::kFirstOuterChild;
            }
            if (frame.outerChildCompletions == 2) {
                frame.invalidMultipleChildren = true;
                return ChildCompletionResult::kMultipleOuterChildren;
            }
            return ChildCompletionResult::kNone;
        }

        [[nodiscard]] ParentCompletion completeParent(
            const std::chrono::steady_clock::time_point parentEnd) noexcept
        {
            if (_parentDepth == 0) {
                return { ParentCompletionOutcome::kFrameMismatch };
            }

            const auto completedDepth = _parentDepth;
            --_parentDepth;
            if (completedDepth > MAX_PARENT_DEPTH) {
                return { ParentCompletionOutcome::kOverflowSuppressed };
            }

            auto& frame = _frames[completedDepth - 1];
            if (!frame.active || _childDepth != frame.baseChildDepth) {
                _childDepth = frame.baseChildDepth;
                frame = {};
                return { ParentCompletionOutcome::kFrameMismatch };
            }

            const auto completedFrame = frame;
            frame = {};
            if (completedFrame.invalidMultipleChildren || completedFrame.outerChildCompletions > 1) {
                return { ParentCompletionOutcome::kInvalidMultipleChildren };
            }
            if (completedFrame.outerChildCompletions == 0) {
                return { ParentCompletionOutcome::kNoChild };
            }
            if (completedFrame.outerChildCompletions != 1 || !completedFrame.hasTailStart) {
                return { ParentCompletionOutcome::kFrameMismatch };
            }
            if (parentEnd < completedFrame.tailStart) {
                return { ParentCompletionOutcome::kTimestampRegression };
            }

            return {
                ParentCompletionOutcome::kSample,
                completedFrame.tailStart,
                completedFrame.selectionMask,
                completedFrame.mode
            };
        }

    private:
        struct ParentFrame
        {
            std::chrono::steady_clock::time_point tailStart{};
            std::size_t baseChildDepth{};
            std::uint32_t selectionMask{};
            std::uint32_t outerChildCompletions{};
            std::uint8_t mode{};
            bool active{};
            bool hasTailStart{};
            bool invalidMultipleChildren{};
        };

        std::array<ParentFrame, MAX_PARENT_DEPTH> _frames{};
        std::size_t _parentDepth{};
        std::size_t _childDepth{};
    };
}
