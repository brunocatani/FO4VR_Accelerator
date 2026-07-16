#include "hooks/HookValidation.h"
#include "hooks/Manager4TailTracker.h"
#include "profiler/MetricAccumulator.h"
#include "profiler/FrameProfiler.h"
#include "profiler/RenderProfiler.h"
#include "profiler/ScenarioState.h"
#include "trace/BoundedMpscQueue.h"
#include "trace/TraceJson.h"
#include "trace/TraceRecord.h"
#include "trace/TraceWriter.h"

#include <array>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <thread>
#include <utility>
#include <vector>

namespace
{
    int failures{};

#define CHECK(expression)                                                                                                                             \
    do {                                                                                                                                              \
        if (!(expression)) {                                                                                                                          \
            std::cerr << __FILE__ << ':' << __LINE__ << ": CHECK failed: " #expression "\n";                                                       \
            ++failures;                                                                                                                               \
        }                                                                                                                                             \
    } while (false)

    std::filesystem::path uniqueTracePath(const std::string_view label)
    {
        const auto nonce = std::chrono::system_clock::now().time_since_epoch().count();
        return std::filesystem::temp_directory_path() /
               ("fo4vr-accelerator-" + std::string(label) + '-' + std::to_string(nonce) + ".jsonl");
    }

    std::string readFile(const std::filesystem::path& path)
    {
        std::ifstream input(path, std::ios::binary);
        return { std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>() };
    }

    std::string_view lineContaining(const std::string_view content, const std::string_view needle)
    {
        const auto position = content.find(needle);
        if (position == std::string_view::npos) {
            return {};
        }
        const auto start = content.rfind('\n', position);
        const auto end = content.find('\n', position);
        const auto lineStart = start == std::string_view::npos ? 0 : start + 1;
        const auto lineEnd = end == std::string_view::npos ? content.size() : end;
        return content.substr(lineStart, lineEnd - lineStart);
    }

    void testFixedTextAndJson()
    {
        accelerator::trace::FixedText text;
        text.assign(std::string(100, 'x'));
        CHECK(text.view().size() == accelerator::trace::TEXT_CAPACITY - 1);
        CHECK(text.view() == std::string(accelerator::trace::TEXT_CAPACITY - 1, 'x'));

        CHECK(accelerator::trace::escapeJson("quote\" slash\\ line\n tab\t") == "quote\\\" slash\\\\ line\\n tab\\t");
        const std::string control(1, '\x01');
        CHECK(accelerator::trace::escapeJson(control) == "\\u0001");

        accelerator::trace::TraceRecord metric{};
        metric.kind = accelerator::trace::RecordKind::kMetric;
        metric.runId = 99;
        metric.sequence = 7;
        metric.scenarioEpoch = 2;
        metric.scenario.assign("loaded-save-1");
        metric.name.assign("frame_boundary_cadence");
        metric.detail.assign("nanoseconds");
        metric.frameFirst = 10;
        metric.frameLast = 20;
        metric.count = 11;
        metric.totalNanoseconds = 123;
        metric.minimumNanoseconds = 4;
        metric.maximumNanoseconds = 20;
        const auto metricJson = accelerator::trace::toJsonLine(metric);
        CHECK(metricJson.find("\"schema\":1") != std::string::npos);
        CHECK(metricJson.find("\"run_id\":99") != std::string::npos);
        CHECK(metricJson.find("\"kind\":\"metric\"") != std::string::npos);
        CHECK(metricJson.find("\"frame_first\":10") != std::string::npos);
        CHECK(metricJson.find("\"count\":11") != std::string::npos);
        CHECK(metricJson.ends_with("}\n"));

        accelerator::trace::TraceRecord diagnostic{};
        diagnostic.kind = accelerator::trace::RecordKind::kDiagnostic;
        diagnostic.name.assign("trace_queue_overflow");
        diagnostic.count = 9;
        const auto diagnosticJson = accelerator::trace::toJsonLine(diagnostic);
        CHECK(diagnosticJson.find("\"count\":9") != std::string::npos);
        CHECK(diagnosticJson.find("\"frame_first\"") == std::string::npos);

        diagnostic.count = 0;
        const auto zeroDiagnosticJson = accelerator::trace::toJsonLine(diagnostic);
        CHECK(zeroDiagnosticJson.find("\"count\":0") != std::string::npos);
    }

    void testScenarioAndMetrics()
    {
        accelerator::profiler::ScenarioState scenario;
        CHECK(scenario.snapshot().epoch == 0);
        CHECK(scenario.snapshot().name.view() == "plugin-load");
        const auto first = scenario.set("main-menu");
        CHECK(first.epoch == 1);
        CHECK(first.name.view() == "main-menu");
        const auto second = scenario.set("loaded-save-1");
        CHECK(second.epoch == 2);
        CHECK(scenario.snapshot().name.view() == "loaded-save-1");

        accelerator::profiler::MetricAccumulator accumulator;
        accumulator.add(8);
        accumulator.add(3);
        accumulator.add(12);
        const auto values = accumulator.snapshotAndReset();
        CHECK(values.count == 3);
        CHECK(values.totalNanoseconds == 23);
        CHECK(values.minimumNanoseconds == 3);
        CHECK(values.maximumNanoseconds == 12);
        const auto empty = accumulator.snapshotAndReset();
        CHECK(empty.count == 0);
        CHECK(empty.minimumNanoseconds == 0);
    }

    void testTraceWriterAndFrameAggregation()
    {
        const auto path = uniqueTracePath("writer");
        std::error_code removeError;
        std::filesystem::remove(path, removeError);

        accelerator::trace::TraceWriter writer;
        CHECK(writer.start(path));
        accelerator::trace::TraceRecord first{};
        first.kind = accelerator::trace::RecordKind::kLifecycle;
        first.name.assign("first");
        accelerator::trace::TraceRecord second{};
        second.kind = accelerator::trace::RecordKind::kDiagnostic;
        second.name.assign("second");
        CHECK(writer.submit(first));
        CHECK(writer.submit(second));

        accelerator::trace::TraceBatch batch{};
        accelerator::trace::TraceRecord third{};
        third.kind = accelerator::trace::RecordKind::kMetric;
        third.name.assign("third");
        accelerator::trace::TraceRecord fourth{};
        fourth.kind = accelerator::trace::RecordKind::kMetric;
        fourth.name.assign("fourth");
        CHECK(batch.tryAppend(third));
        CHECK(batch.tryAppend(fourth));
        CHECK(writer.submitBatch(std::move(batch)));
        writer.stop();
        CHECK(!writer.running());
        CHECK(!writer.writeFailed());
        CHECK(!writer.submit(first));

        const auto writerOutput = readFile(path);
        CHECK(writerOutput.find("\"run_id\":0") == std::string::npos);
        CHECK(writerOutput.find("\"sequence\":1") != std::string::npos);
        CHECK(writerOutput.find("\"sequence\":2") != std::string::npos);
        CHECK(writerOutput.find("\"sequence\":3") != std::string::npos);
        CHECK(writerOutput.find("\"sequence\":4") != std::string::npos);
        CHECK(writerOutput.find("\"name\":\"first\"") < writerOutput.find("\"name\":\"second\""));
        CHECK(writerOutput.find("\"name\":\"second\"") < writerOutput.find("\"name\":\"third\""));
        CHECK(writerOutput.find("\"name\":\"third\"") < writerOutput.find("\"name\":\"fourth\""));
        std::filesystem::remove(path, removeError);

        accelerator::trace::TraceBatch capacityBatch{};
        accelerator::trace::TraceRecord capacityRecord{};
        for (std::size_t index = 0; index < accelerator::trace::TRACE_BATCH_CAPACITY; ++index) {
            CHECK(capacityBatch.tryAppend(capacityRecord));
        }
        CHECK(!capacityBatch.tryAppend(capacityRecord));

        const auto profilerPath = uniqueTracePath("profiler");
        std::filesystem::remove(profilerPath, removeError);
        accelerator::trace::TraceWriter profilerWriter;
        CHECK(profilerWriter.start(profilerPath));
        accelerator::profiler::ScenarioState scenario;
        accelerator::profiler::FrameProfiler profiler(profilerWriter, scenario);
        const auto start = std::chrono::steady_clock::time_point(std::chrono::seconds(10));
        profiler.onFrameBoundary(start);
        profiler.completeFrameBoundary(5);
        profiler.onFrameBoundary(start + std::chrono::milliseconds(500));
        profiler.completeFrameBoundary(6);
        profiler.onFrameBoundary(start + std::chrono::seconds(1));
        profiler.completeFrameBoundary(7);
        profiler.onFrameBoundary(start + std::chrono::milliseconds(1500));
        profiler.completeFrameBoundary(8);
        profiler.onFrameBoundary(start + std::chrono::seconds(2));
        profiler.completeFrameBoundary(9);
        profilerWriter.stop();

        const auto profilerOutput = readFile(profilerPath);
        const auto cadenceLine = lineContaining(profilerOutput, "\"name\":\"frame_boundary_cadence\"");
        const auto overheadLine = lineContaining(profilerOutput, "\"name\":\"accelerator_hook_overhead\"");
        const auto publicationLine = lineContaining(profilerOutput, "\"name\":\"frame_report_publication_overhead\"");
        CHECK(!cadenceLine.empty());
        CHECK(cadenceLine.find("\"frame_first\":1") != std::string_view::npos);
        CHECK(cadenceLine.find("\"frame_last\":3") != std::string_view::npos);
        CHECK(cadenceLine.find("\"count\":2") != std::string_view::npos);
        CHECK(overheadLine.find("\"count\":3") != std::string_view::npos);
        CHECK(overheadLine.find("\"total_ns\":18") != std::string_view::npos);
        CHECK(publicationLine.find("\"count\":1") != std::string_view::npos);
        std::filesystem::remove(profilerPath, removeError);
    }

    void testManager4TailTracker()
    {
        using Tracker = accelerator::hooks::Manager4TailTracker;
        using InputClass = accelerator::hooks::Manager4TailInputClass;
        using Begin = Tracker::ParentBeginResult;
        using Child = Tracker::ChildCompletionResult;
        using Outcome = Tracker::ParentCompletionOutcome;
        const auto at = [](const std::int64_t nanoseconds) {
            return std::chrono::steady_clock::time_point(std::chrono::nanoseconds(nanoseconds));
        };

        CHECK(accelerator::hooks::classifyManager4TailInput(0x3, 2) == InputClass::kMask3Mode2);
        CHECK(accelerator::hooks::classifyManager4TailInput(0x3, 3) == InputClass::kMask3Mode3);
        CHECK(accelerator::hooks::classifyManager4TailInput(0x5, 2) == InputClass::kMask5Mode2);
        CHECK(accelerator::hooks::classifyManager4TailInput(0x5, 3) == InputClass::kMask5Mode3);
        CHECK(accelerator::hooks::classifyManager4TailInput(0x9, 2) == InputClass::kMask9Mode2);
        CHECK(accelerator::hooks::classifyManager4TailInput(0x9, 3) == InputClass::kMask9Mode3);
        CHECK(accelerator::hooks::classifyManager4TailInput(0xF, 2) == InputClass::kMaskFMode2);
        CHECK(accelerator::hooks::classifyManager4TailInput(0xF, 3) == InputClass::kMaskFMode3);
        CHECK(accelerator::hooks::classifyManager4TailInput(0xF, 4) == InputClass::kUnexpected);
        CHECK(accelerator::hooks::classifyManager4TailInput(0x7, 2) == InputClass::kUnexpected);

        Tracker tracker;
        CHECK(tracker.beginParent(0x3, 2) == Begin::kTracked);
        tracker.beginChild();
        CHECK(tracker.completeChild(at(10)) == Child::kFirstOuterChild);
        const auto sample = tracker.completeParent(at(25));
        CHECK(sample.outcome == Outcome::kSample);
        CHECK(sample.tailStart == at(10));
        CHECK(sample.selectionMask == 0x3);
        CHECK(sample.mode == 2);

        CHECK(tracker.beginParent(0x5, 3) == Begin::kTracked);
        CHECK(tracker.completeParent(at(30)).outcome == Outcome::kNoChild);

        CHECK(tracker.beginParent(0x9, 2) == Begin::kTracked);
        tracker.beginChild();
        CHECK(tracker.completeChild(at(40)) == Child::kFirstOuterChild);
        tracker.beginChild();
        CHECK(tracker.completeChild(at(41)) == Child::kMultipleOuterChildren);
        CHECK(tracker.completeParent(at(50)).outcome == Outcome::kInvalidMultipleChildren);

        CHECK(tracker.beginParent(0x3, 2) == Begin::kTracked);
        tracker.beginChild();
        CHECK(tracker.beginParent(0xF, 3) == Begin::kTracked);
        tracker.beginChild();
        CHECK(tracker.completeChild(at(60)) == Child::kFirstOuterChild);
        const auto nested = tracker.completeParent(at(70));
        CHECK(nested.outcome == Outcome::kSample);
        CHECK(nested.selectionMask == 0xF);
        CHECK(tracker.completeChild(at(80)) == Child::kFirstOuterChild);
        const auto outer = tracker.completeParent(at(90));
        CHECK(outer.outcome == Outcome::kSample);
        CHECK(outer.selectionMask == 0x3);

        for (std::size_t depth = 0; depth < Tracker::MAX_PARENT_DEPTH; ++depth) {
            CHECK(tracker.beginParent(0x3, 2) == Begin::kTracked);
        }
        CHECK(tracker.beginParent(0x3, 2) == Begin::kStackOverflow);
        CHECK(tracker.completeParent(at(100)).outcome == Outcome::kOverflowSuppressed);
        for (std::size_t depth = 0; depth < Tracker::MAX_PARENT_DEPTH; ++depth) {
            CHECK(tracker.completeParent(at(100)).outcome == Outcome::kNoChild);
        }

        CHECK(tracker.completeChild(at(100)) == Child::kDepthUnderflow);
        CHECK(tracker.completeParent(at(100)).outcome == Outcome::kFrameMismatch);

        CHECK(tracker.beginParent(0xF, 2) == Begin::kTracked);
        tracker.beginChild();
        CHECK(tracker.completeChild(at(200)) == Child::kFirstOuterChild);
        CHECK(tracker.completeParent(at(199)).outcome == Outcome::kTimestampRegression);
    }

    void testRenderAggregation()
    {
        const auto path = uniqueTracePath("render-profiler");
        std::error_code removeError;
        std::filesystem::remove(path, removeError);

        accelerator::trace::TraceWriter writer;
        CHECK(writer.start(path));
        accelerator::profiler::ScenarioState scenario;
        (void)scenario.set("loaded-save-1");
        accelerator::profiler::RenderProfiler profiler(writer, scenario);
        using Boundary = accelerator::profiler::RenderTimingBoundary;
        using Counter = accelerator::profiler::RenderCounterBoundary;
        const auto start = std::chrono::steady_clock::time_point(std::chrono::seconds(20));

        profiler.record(Boundary::kProducerGroup1, 1, start, 1);
        profiler.record(Boundary::kProducerGroup2, 2, start, 1);
        profiler.record(Boundary::kProducerGroup2ManagerCall1, 101, start, 1);
        profiler.record(Boundary::kProducerGroup2ManagerCall2, 102, start, 1);
        profiler.record(Boundary::kProducerGroup2ManagerCall3, 103, start, 1);
        profiler.record(Boundary::kProducerGroup2ManagerCall4, 104, start, 1);
        profiler.record(Boundary::kProducerGroup2ManagerCall4PageConstruction, 108, start, 1);
        profiler.record(Boundary::kProducerGroup2ManagerCall4DirectTraversal, 109, start, 1);
        profiler.record(Boundary::kProducerGroup2ManagerCall4AlternateTraversal, 110, start, 1);
        profiler.record(Boundary::kProducerGroup2ManagerCall4PriorWorkDrain, 111, start, 1);
        profiler.record(Boundary::kProducerGroup2ManagerCall4RecordProcessPublish, 112, start, 1);
        profiler.record(Boundary::kProducerGroup2ManagerCall4DirectRecordProcess, 113, start, 1);
        profiler.record(Boundary::kProducerGroup2ManagerCall4SelectedLaneProcessTail, 114, start, 1);
        profiler.record(Boundary::kProducerGroup2ManagerCall4TailMask3Mode2, 115, start, 1);
        profiler.record(Boundary::kProducerGroup2ManagerCall4TailMask3Mode3, 116, start, 1);
        profiler.record(Boundary::kProducerGroup2ManagerCall4TailMask5Mode2, 117, start, 1);
        profiler.record(Boundary::kProducerGroup2ManagerCall4TailMask5Mode3, 118, start, 1);
        profiler.record(Boundary::kProducerGroup2ManagerCall4TailMask9Mode2, 119, start, 1);
        profiler.record(Boundary::kProducerGroup2ManagerCall4TailMask9Mode3, 120, start, 1);
        profiler.record(Boundary::kProducerGroup2ManagerCall4TailMaskFMode2, 121, start, 1);
        profiler.record(Boundary::kProducerGroup2ManagerCall4TailMaskFMode3, 122, start, 1);
        profiler.record(Boundary::kProducerGroup2ManagerCall4TailUnexpectedInput, 123, start, 1);
        profiler.recordCounter(Counter::kManagerCall4TailStackOverflow, 2, start, 1);
        profiler.recordCounter(Counter::kManagerCall4TailChildDepthUnderflow, 3, start, 1);
        profiler.recordCounter(Counter::kManagerCall4TailMultipleOuterChildren, 4, start, 1);
        profiler.recordCounter(Counter::kManagerCall4TailFrameMismatch, 5, start, 1);
        profiler.record(Boundary::kProducerGroup2ManagerCall5, 105, start, 1);
        profiler.record(Boundary::kProducerGroup2OwnedPublishA, 106, start, 1);
        profiler.record(Boundary::kProducerGroup2OwnedPublishB, 107, start, 1);
        profiler.record(Boundary::kProducerGroup3, 3, start, 1);
        profiler.record(Boundary::kProducerGroup4, 4, start, 1);
        profiler.record(Boundary::kProducerGroup5, 5, start, 1);
        profiler.record(Boundary::kSubmissionBarrier, 4, start, 1);
        profiler.record(Boundary::kPrimarySceneBody, 10, start, 1);
        profiler.record(Boundary::kPrimaryRenderGroup, 20, start, 1);

        profiler.record(Boundary::kProducerGroup1, 6, start + std::chrono::milliseconds(500), 2);
        profiler.record(Boundary::kProducerGroup2, 7, start + std::chrono::milliseconds(500), 2);
        profiler.record(Boundary::kProducerGroup2ManagerCall1, 201, start + std::chrono::milliseconds(500), 2);
        profiler.record(Boundary::kProducerGroup2ManagerCall2, 202, start + std::chrono::milliseconds(500), 2);
        profiler.record(Boundary::kProducerGroup2ManagerCall3, 203, start + std::chrono::milliseconds(500), 2);
        profiler.record(Boundary::kProducerGroup2ManagerCall4, 204, start + std::chrono::milliseconds(500), 2);
        profiler.record(Boundary::kProducerGroup2ManagerCall4PageConstruction, 208, start + std::chrono::milliseconds(500), 2);
        profiler.record(Boundary::kProducerGroup2ManagerCall4DirectTraversal, 209, start + std::chrono::milliseconds(500), 2);
        profiler.record(Boundary::kProducerGroup2ManagerCall4AlternateTraversal, 210, start + std::chrono::milliseconds(500), 2);
        profiler.record(Boundary::kProducerGroup2ManagerCall4PriorWorkDrain, 211, start + std::chrono::milliseconds(500), 2);
        profiler.record(Boundary::kProducerGroup2ManagerCall4RecordProcessPublish, 212, start + std::chrono::milliseconds(500), 2);
        profiler.record(Boundary::kProducerGroup2ManagerCall4DirectRecordProcess, 213, start + std::chrono::milliseconds(500), 2);
        profiler.record(Boundary::kProducerGroup2ManagerCall5, 205, start + std::chrono::milliseconds(500), 2);
        profiler.record(Boundary::kProducerGroup2OwnedPublishA, 206, start + std::chrono::milliseconds(500), 2);
        profiler.record(Boundary::kProducerGroup2OwnedPublishB, 207, start + std::chrono::milliseconds(500), 2);
        profiler.record(Boundary::kProducerGroup3, 8, start + std::chrono::milliseconds(500), 2);
        profiler.record(Boundary::kProducerGroup4, 9, start + std::chrono::milliseconds(500), 2);
        profiler.record(Boundary::kProducerGroup5, 10, start + std::chrono::milliseconds(500), 2);
        profiler.record(Boundary::kSubmissionBarrier, 5, start + std::chrono::milliseconds(500), 2);
        profiler.record(Boundary::kPrimarySceneBody, 11, start + std::chrono::milliseconds(500), 2);
        profiler.record(Boundary::kPrimarySceneBody, 12, start + std::chrono::milliseconds(500), 2);
        profiler.record(Boundary::kPrimaryRenderGroup, 25, start + std::chrono::milliseconds(500), 2);

        profiler.record(Boundary::kProducerGroup1, 11, start + std::chrono::seconds(1), 3);
        profiler.record(Boundary::kProducerGroup2, 12, start + std::chrono::seconds(1), 3);
        profiler.record(Boundary::kProducerGroup2ManagerCall1, 301, start + std::chrono::seconds(1), 3);
        profiler.record(Boundary::kProducerGroup2ManagerCall2, 302, start + std::chrono::seconds(1), 3);
        profiler.record(Boundary::kProducerGroup2ManagerCall3, 303, start + std::chrono::seconds(1), 3);
        profiler.record(Boundary::kProducerGroup2ManagerCall4, 304, start + std::chrono::seconds(1), 3);
        profiler.record(Boundary::kProducerGroup2ManagerCall4PageConstruction, 308, start + std::chrono::seconds(1), 3);
        profiler.record(Boundary::kProducerGroup2ManagerCall4DirectTraversal, 309, start + std::chrono::seconds(1), 3);
        profiler.record(Boundary::kProducerGroup2ManagerCall4AlternateTraversal, 310, start + std::chrono::seconds(1), 3);
        profiler.record(Boundary::kProducerGroup2ManagerCall4PriorWorkDrain, 311, start + std::chrono::seconds(1), 3);
        profiler.record(Boundary::kProducerGroup2ManagerCall4RecordProcessPublish, 312, start + std::chrono::seconds(1), 3);
        profiler.record(Boundary::kProducerGroup2ManagerCall4DirectRecordProcess, 313, start + std::chrono::seconds(1), 3);
        profiler.record(Boundary::kProducerGroup2ManagerCall5, 305, start + std::chrono::seconds(1), 3);
        profiler.record(Boundary::kProducerGroup2OwnedPublishA, 306, start + std::chrono::seconds(1), 3);
        profiler.record(Boundary::kProducerGroup2OwnedPublishB, 307, start + std::chrono::seconds(1), 3);
        profiler.record(Boundary::kProducerGroup3, 13, start + std::chrono::seconds(1), 3);
        profiler.record(Boundary::kProducerGroup4, 14, start + std::chrono::seconds(1), 3);
        profiler.record(Boundary::kProducerGroup5, 15, start + std::chrono::seconds(1), 3);
        profiler.record(Boundary::kSubmissionBarrier, 6, start + std::chrono::seconds(1), 3);
        profiler.record(Boundary::kPrimarySceneBody, 13, start + std::chrono::seconds(1), 3);
        profiler.record(Boundary::kPrimaryRenderGroup, 30, start + std::chrono::seconds(1), 3);
        profiler.record(Boundary::kPrimaryRenderGroup, 31, start + std::chrono::seconds(2), 4);
        writer.stop();

        const auto output = readFile(path);
        const auto outer = lineContaining(output, "\"name\":\"primary_render_group_total\"");
        const auto body = lineContaining(output, "\"name\":\"primary_scene_body_total\"");
        const auto producer1 = lineContaining(output, "\"name\":\"render_producer_group_1_total\"");
        const auto producer2 = lineContaining(output, "\"name\":\"render_producer_group_2_total\"");
        const auto producer2Manager1 = lineContaining(output, "\"name\":\"render_producer_group_2_manager_call_1_total\"");
        const auto producer2Manager2 = lineContaining(output, "\"name\":\"render_producer_group_2_manager_call_2_total\"");
        const auto producer2Manager3 = lineContaining(output, "\"name\":\"render_producer_group_2_manager_call_3_total\"");
        const auto producer2Manager4 = lineContaining(output, "\"name\":\"render_producer_group_2_manager_call_4_total\"");
        const auto producer2Manager4PageConstruction = lineContaining(output, "\"name\":\"render_producer_group_2_m4_page_construction_total\"");
        const auto producer2Manager4DirectTraversal = lineContaining(output, "\"name\":\"render_producer_group_2_m4_direct_traversal_total\"");
        const auto producer2Manager4AlternateTraversal = lineContaining(output, "\"name\":\"render_producer_group_2_m4_alternate_traversal_total\"");
        const auto producer2Manager4PriorWorkDrain = lineContaining(output, "\"name\":\"render_producer_group_2_m4_prior_work_drain_total\"");
        const auto producer2Manager4RecordProcessPublish = lineContaining(output, "\"name\":\"render_producer_group_2_m4_record_process_publish_total\"");
        const auto producer2Manager4DirectRecordProcess = lineContaining(output, "\"name\":\"render_producer_group_2_m4_direct_record_process_total\"");
        const auto producer2Manager4Tail = lineContaining(output, "\"name\":\"render_producer_group_2_m4_selected_lane_process_tail_total\"");
        const auto producer2Manager4TailMask3Mode2 = lineContaining(output, "\"name\":\"render_producer_group_2_m4_tail_mask_3_mode_2_total\"");
        const auto producer2Manager4TailMask3Mode3 = lineContaining(output, "\"name\":\"render_producer_group_2_m4_tail_mask_3_mode_3_total\"");
        const auto producer2Manager4TailMask5Mode2 = lineContaining(output, "\"name\":\"render_producer_group_2_m4_tail_mask_5_mode_2_total\"");
        const auto producer2Manager4TailMask5Mode3 = lineContaining(output, "\"name\":\"render_producer_group_2_m4_tail_mask_5_mode_3_total\"");
        const auto producer2Manager4TailMask9Mode2 = lineContaining(output, "\"name\":\"render_producer_group_2_m4_tail_mask_9_mode_2_total\"");
        const auto producer2Manager4TailMask9Mode3 = lineContaining(output, "\"name\":\"render_producer_group_2_m4_tail_mask_9_mode_3_total\"");
        const auto producer2Manager4TailMaskFMode2 = lineContaining(output, "\"name\":\"render_producer_group_2_m4_tail_mask_f_mode_2_total\"");
        const auto producer2Manager4TailMaskFMode3 = lineContaining(output, "\"name\":\"render_producer_group_2_m4_tail_mask_f_mode_3_total\"");
        const auto producer2Manager4TailUnexpected = lineContaining(output, "\"name\":\"render_producer_group_2_m4_tail_unexpected_input_total\"");
        const auto tailStackOverflow = lineContaining(output, "\"name\":\"render_m4_tail_tracker_stack_overflow\"");
        const auto tailChildUnderflow = lineContaining(output, "\"name\":\"render_m4_tail_tracker_child_depth_underflow\"");
        const auto tailMultipleChildren = lineContaining(output, "\"name\":\"render_m4_tail_tracker_multiple_outer_children\"");
        const auto tailFrameMismatch = lineContaining(output, "\"name\":\"render_m4_tail_tracker_frame_mismatch\"");
        const auto tailTimestampRegression = lineContaining(output, "\"name\":\"render_m4_tail_tracker_timestamp_regression\"");
        const auto producer2Manager5 = lineContaining(output, "\"name\":\"render_producer_group_2_manager_call_5_total\"");
        const auto producer2OwnedA = lineContaining(output, "\"name\":\"render_producer_group_2_owned_publish_a_total\"");
        const auto producer2OwnedB = lineContaining(output, "\"name\":\"render_producer_group_2_owned_publish_b_total\"");
        const auto producer3 = lineContaining(output, "\"name\":\"render_producer_group_3_total\"");
        const auto producer4 = lineContaining(output, "\"name\":\"render_producer_group_4_total\"");
        const auto producer5 = lineContaining(output, "\"name\":\"render_producer_group_5_total\"");
        const auto barrier = lineContaining(output, "\"name\":\"render_submission_barrier_wait\"");
        const auto publicationOverhead = lineContaining(output, "\"name\":\"render_report_publication_overhead\"");
        CHECK(outer.find("\"frame_first\":1") != std::string_view::npos);
        CHECK(outer.find("\"frame_last\":3") != std::string_view::npos);
        CHECK(outer.find("\"count\":3") != std::string_view::npos);
        CHECK(outer.find("\"total_ns\":75") != std::string_view::npos);
        CHECK(outer.find("\"min_ns\":20") != std::string_view::npos);
        CHECK(outer.find("\"max_ns\":30") != std::string_view::npos);
        CHECK(body.find("\"count\":4") != std::string_view::npos);
        CHECK(body.find("\"total_ns\":46") != std::string_view::npos);
        CHECK(producer1.find("\"count\":3") != std::string_view::npos);
        CHECK(producer1.find("\"total_ns\":18") != std::string_view::npos);
        CHECK(producer2.find("\"total_ns\":21") != std::string_view::npos);
        CHECK(producer2Manager1.find("\"count\":3") != std::string_view::npos);
        CHECK(producer2Manager1.find("\"total_ns\":603") != std::string_view::npos);
        CHECK(producer2Manager2.find("\"total_ns\":606") != std::string_view::npos);
        CHECK(producer2Manager3.find("\"total_ns\":609") != std::string_view::npos);
        CHECK(producer2Manager4.find("\"total_ns\":612") != std::string_view::npos);
        CHECK(producer2Manager4PageConstruction.find("\"total_ns\":624") != std::string_view::npos);
        CHECK(producer2Manager4DirectTraversal.find("\"total_ns\":627") != std::string_view::npos);
        CHECK(producer2Manager4AlternateTraversal.find("\"total_ns\":630") != std::string_view::npos);
        CHECK(producer2Manager4PriorWorkDrain.find("\"total_ns\":633") != std::string_view::npos);
        CHECK(producer2Manager4RecordProcessPublish.find("\"total_ns\":636") != std::string_view::npos);
        CHECK(producer2Manager4DirectRecordProcess.find("\"total_ns\":639") != std::string_view::npos);
        CHECK(producer2Manager4Tail.find("\"total_ns\":114") != std::string_view::npos);
        CHECK(producer2Manager4TailMask3Mode2.find("\"total_ns\":115") != std::string_view::npos);
        CHECK(producer2Manager4TailMask3Mode3.find("\"total_ns\":116") != std::string_view::npos);
        CHECK(producer2Manager4TailMask5Mode2.find("\"total_ns\":117") != std::string_view::npos);
        CHECK(producer2Manager4TailMask5Mode3.find("\"total_ns\":118") != std::string_view::npos);
        CHECK(producer2Manager4TailMask9Mode2.find("\"total_ns\":119") != std::string_view::npos);
        CHECK(producer2Manager4TailMask9Mode3.find("\"total_ns\":120") != std::string_view::npos);
        CHECK(producer2Manager4TailMaskFMode2.find("\"total_ns\":121") != std::string_view::npos);
        CHECK(producer2Manager4TailMaskFMode3.find("\"total_ns\":122") != std::string_view::npos);
        CHECK(producer2Manager4TailUnexpected.find("\"total_ns\":123") != std::string_view::npos);
        CHECK(tailStackOverflow.find("\"count\":2") != std::string_view::npos);
        CHECK(tailChildUnderflow.find("\"count\":3") != std::string_view::npos);
        CHECK(tailMultipleChildren.find("\"count\":4") != std::string_view::npos);
        CHECK(tailFrameMismatch.find("\"count\":5") != std::string_view::npos);
        CHECK(tailTimestampRegression.find("\"count\":0") != std::string_view::npos);
        CHECK(producer2Manager5.find("\"total_ns\":615") != std::string_view::npos);
        CHECK(producer2OwnedA.find("\"total_ns\":618") != std::string_view::npos);
        CHECK(producer2OwnedB.find("\"total_ns\":621") != std::string_view::npos);
        CHECK(producer3.find("\"total_ns\":24") != std::string_view::npos);
        CHECK(producer4.find("\"total_ns\":27") != std::string_view::npos);
        CHECK(producer5.find("\"total_ns\":30") != std::string_view::npos);
        CHECK(barrier.find("\"count\":3") != std::string_view::npos);
        CHECK(barrier.find("\"total_ns\":15") != std::string_view::npos);
        CHECK(barrier.find("\"scenario\":\"loaded-save-1\"") != std::string_view::npos);
        CHECK(publicationOverhead.find("\"count\":1") != std::string_view::npos);
        std::filesystem::remove(path, removeError);
    }

    void testHookValidation()
    {
        constexpr std::uintptr_t callsite = 0x1000;
        constexpr std::uintptr_t vanillaTarget = 0x2000;
        constexpr std::array<std::uint8_t, 4> suffix{ 0x48, 0x8B, 0x01, 0x90 };
        constexpr std::array<std::uint8_t, 3> targetPrefix{ 0x40, 0x53, 0x48 };
        std::array<std::uint8_t, 5 + suffix.size()> callBytes{};
        callBytes[0] = 0xE8;
        const auto displacement = static_cast<std::int32_t>(vanillaTarget - (callsite + 5));
        std::memcpy(callBytes.data() + 1, &displacement, sizeof(displacement));
        std::copy(suffix.begin(), suffix.end(), callBytes.begin() + 5);

        auto inspection = accelerator::hooks::inspectRelativeCall(callsite, std::span<const std::uint8_t>(callBytes), suffix,
            vanillaTarget, std::span<const std::uint8_t>(targetPrefix), targetPrefix, true);
        CHECK(inspection.verdict == accelerator::hooks::CallsiteVerdict::kVanilla);
        CHECK(inspection.currentTarget == vanillaTarget);
        CHECK(inspection.accepted());

        constexpr std::uintptr_t existingHook = 0x3000;
        const auto existingDisplacement = static_cast<std::int32_t>(existingHook - (callsite + 5));
        std::memcpy(callBytes.data() + 1, &existingDisplacement, sizeof(existingDisplacement));
        inspection = accelerator::hooks::inspectRelativeCall(callsite, std::span<const std::uint8_t>(callBytes), suffix,
            vanillaTarget, {}, targetPrefix, true);
        CHECK(inspection.verdict == accelerator::hooks::CallsiteVerdict::kExistingHook);
        CHECK(inspection.currentTarget == existingHook);

        callBytes[5] ^= 0xFF;
        inspection = accelerator::hooks::inspectRelativeCall(callsite, std::span<const std::uint8_t>(callBytes), suffix,
            vanillaTarget, {}, targetPrefix, true);
        CHECK(inspection.verdict == accelerator::hooks::CallsiteVerdict::kUnexpectedSurroundings);
        callBytes[5] ^= 0xFF;
        callBytes[0] = 0x90;
        inspection = accelerator::hooks::inspectRelativeCall(callsite, std::span<const std::uint8_t>(callBytes), suffix,
            vanillaTarget, {}, targetPrefix, true);
        CHECK(inspection.verdict == accelerator::hooks::CallsiteVerdict::kInvalidOpcode);
    }

    void testBoundedQueue()
    {
        accelerator::trace::BoundedMpscQueue<std::uint32_t, 4> queue;
        CHECK(queue.tryPush(1));
        CHECK(queue.tryPush(2));
        CHECK(queue.tryPush(3));
        CHECK(queue.tryPush(4));
        CHECK(!queue.tryPush(5));
        std::uint32_t value{};
        CHECK(queue.tryPop(value) && value == 1);
        CHECK(queue.tryPop(value) && value == 2);
        CHECK(queue.tryPush(5));
        CHECK(queue.tryPop(value) && value == 3);
        CHECK(queue.tryPop(value) && value == 4);
        CHECK(queue.tryPop(value) && value == 5);
        CHECK(!queue.tryPop(value));
    }

    struct ProducerValue
    {
        std::uint32_t producer{};
        std::uint32_t sequence{};
    };

    void testMultiProducerQueue()
    {
        constexpr std::uint32_t producerCount = 3;
        constexpr std::uint32_t valuesPerProducer = 1000;
        constexpr std::uint32_t totalValues = producerCount * valuesPerProducer;
        accelerator::trace::BoundedMpscQueue<ProducerValue, 64> queue;
        std::atomic<bool> begin{};
        std::atomic<bool> abort{};
        std::vector<std::thread> producers;
        producers.reserve(producerCount);

        for (std::uint32_t producer = 0; producer < producerCount; ++producer) {
            producers.emplace_back([&, producer] {
                while (!begin.load(std::memory_order_acquire) && !abort.load(std::memory_order_acquire)) {
                    std::this_thread::yield();
                }
                for (std::uint32_t sequence = 0; sequence < valuesPerProducer && !abort.load(std::memory_order_acquire); ++sequence) {
                    while (!queue.tryPush({ producer, sequence }) && !abort.load(std::memory_order_acquire)) {
                        std::this_thread::yield();
                    }
                }
            });
        }

        std::array<std::vector<bool>, producerCount> seen{};
        for (auto& producerSeen : seen) {
            producerSeen.resize(valuesPerProducer);
        }

        begin.store(true, std::memory_order_release);
        std::uint32_t received{};
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(5);
        while (received < totalValues && std::chrono::steady_clock::now() < deadline) {
            ProducerValue current{};
            if (queue.tryPop(current)) {
                CHECK(current.producer < producerCount);
                CHECK(current.sequence < valuesPerProducer);
                if (current.producer < producerCount && current.sequence < valuesPerProducer) {
                    CHECK(!seen[current.producer][current.sequence]);
                    seen[current.producer][current.sequence] = true;
                }
                ++received;
            } else {
                std::this_thread::yield();
            }
        }
        abort.store(true, std::memory_order_release);
        for (auto& producer : producers) {
            producer.join();
        }
        CHECK(received == totalValues);
        for (const auto& producerSeen : seen) {
            for (const bool wasSeen : producerSeen) {
                CHECK(wasSeen);
            }
        }
    }
}

int main()
{
    testFixedTextAndJson();
    testScenarioAndMetrics();
    testTraceWriterAndFrameAggregation();
    testManager4TailTracker();
    testRenderAggregation();
    testHookValidation();
    testBoundedQueue();
    testMultiProducerQueue();

    if (failures != 0) {
        std::cerr << failures << " test assertion(s) failed.\n";
        return 1;
    }
    std::cout << "FO4VR Accelerator core tests passed.\n";
    return 0;
}
