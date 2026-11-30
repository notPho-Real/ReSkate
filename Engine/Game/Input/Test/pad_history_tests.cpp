#include "Engine/Game/Input/pad_history.h"
#include <cstdlib>
#include <iostream>
#include <limits>
using namespace dingosdk::input;
namespace {
unsigned checks{};
void check(bool ok, const char* message) {
    ++checks;
    if (!ok) { std::cerr << message << '\n'; std::exit(1); }
}
void transitions() {
    for (const unsigned hz : {30u, 60u, 120u}) {
        PadHistory history;
        PadOutput pad{};
        history.observe(0, pad, 1000, true);
        auto baseline = history.read(0, std::nullopt, 1000, true);
        check(baseline.status == PadHistory::Status::baseline && !baseline.count, "subscribe without invented presses");
        const auto cursor = baseline.cursor;
        pad.left_trigger = 255; history.observe(0, pad, 1001, true);
        pad.left_trigger = 0; history.observe(0, pad, 1003, true);
        pad.buttons = 0x1000; history.observe(0, pad, 1004, true);
        pad.buttons = 0; history.observe(0, pad, 1005, true);
        auto page = history.read(0, cursor, 1000 + 1000 / hz, true);
        check(page.status == PadHistory::Status::ready && page.count == 4 && !page.lost, "quick edges survive delayed Luau callback");
        check(page.events[0].at == 1001 && page.events[1].at == 1003 &&
            page.events[2].at == 1004 && page.events[3].at == 1005, "original physical times retained");
        check(page.events[0].pad.left_trigger == 255 && !page.events[1].pad.left_trigger &&
            page.events[2].pad.buttons == 0x1000 && !page.events[3].pad.buttons, "original states retained");
        check(!history.read(0, page.cursor, 1040, true).count, "cursor does not replay");
        history.observe(0, pad, 1041, true);
        check(!history.read(0, page.cursor, 1042, true).count, "unchanged polling is not an edge");
        pad.buttons = 0x1000;
        history.observe(0, pad, 1043, false);
        history.observe(0, pad, 1044, true);
        page = history.read(0, cursor, 1045, true);
        check(page.status == PadHistory::Status::reset && !page.count &&
            page.current->buttons == 0x1000, "focus return establishes held baseline only");
        const auto renewed = page.cursor;
        history.observe(0, std::nullopt, 1046, true);
        history.observe(0, pad, 1047, true);
        check(history.read(0, renewed, 1048, true).status == PadHistory::Status::reset, "disconnect invalidates cursor");
        page = history.read(0, std::nullopt, 1048, true);
        history.observe(0, pad, 10, true);
        check(history.read(0, page.cursor, 11, true).status == PadHistory::Status::reset, "clock rollback invalidates held history");
        page = history.read(0, std::nullopt, 11, true);
        history.observe(0, pad, 1000, true);
        check(history.read(0, page.cursor, 1001, true).status == PadHistory::Status::reset, "polling gap cannot bridge episodes");
        check(history.read(0, std::nullopt, 1251, true).status == PadHistory::Status::unavailable, "stale capture is unavailable");
    }
}
void bounded_pages() {
    PadHistory history;
    PadOutput pad{};
    history.observe(0, pad, 1000, true);
    auto cursor = history.read(0, std::nullopt, 1000, true).cursor;
    for (unsigned i = 1; i <= 300; ++i) {
        pad.buttons = static_cast<std::uint16_t>(i);
        history.observe(0, pad, 1000 + i, true);
    }
    auto page = history.read(0, cursor, 1301, true);
    check(page.lost == 44 && page.count == 64 && page.events[0].sequence == 45, "overflow is explicit and pages are bounded");
    unsigned total{};
    for (;;) {
        total += static_cast<unsigned>(page.count);
        cursor = page.cursor;
        page = history.read(0, cursor, 1302, true);
        check(!page.lost, "loss is not counted again after acknowledgement");
        if (!page.count) break;
    }
    check(total == 256, "all retained pages delivered once");
    ++cursor.position.after;
    check(history.read(0, cursor, 1303, true).status == PadHistory::Status::ahead, "future cursor refused");
    history.observe(1, pad, 1304, true);
    check(history.read(1, cursor, 1304, true).status == PadHistory::Status::reset, "cross-controller cursor cannot borrow history");
    check(history.read(5, std::nullopt, 1304, true).status == PadHistory::Status::unavailable, "invalid controller refused");
    check(history.read(0, std::nullopt, 1304, false).status == PadHistory::Status::unavailable, "read permission context withdrawal clears history");
    check(history.read(1, std::nullopt, 1305, true).status == PadHistory::Status::unavailable, "focus withdrawal clears every route");
}
void cursor_text() {
    const PadHistory::Cursor cursor{4, {std::numeric_limits<std::uint64_t>::max(), 9007199254740993ULL}};
    const auto parsed = PadHistory::decode(PadHistory::encode(cursor));
    check(parsed && *parsed == cursor, "64-bit identity survives scripting number precision");
    for (auto text : {"", "0:0:1", "5:1:1", "-1:1:1", "0:1:-1", "0:1:1:1", "0:1:", "0:01:1",
        "0:1:1x", "0:1:18446744073709551616", "0:1: 1", "0:1:+1"})
        check(!PadHistory::decode(text), "malformed cursor refused");
}
}
int main() { transitions(); bounded_pages(); cursor_text(); std::cout << checks << " pad history checks passed\n"; }
