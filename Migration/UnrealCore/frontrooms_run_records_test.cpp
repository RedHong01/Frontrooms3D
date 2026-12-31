#include "FrontRoomsRunRecords.hpp"

#include <cassert>
#include <iostream>
#include <set>
#include <string>

using namespace frontrooms::migration::run_records;

static void Learning() {
    RunRecords records;
    assert(!records.Load({"", 0, 3, 0}));
    assert(records.BeginRun() && records.Deepest() == 1 && !records.HasRecord() && !records.BeginRun());
    assert(records.Learn(Rule::RunRoomRingsAlarm) && !records.Learn(Rule::RunRoomRingsAlarm));
    assert(records.Learn(Rule::ComesToSound));
    // Kept at once, shown on no screen before the next safe moment.
    assert(records.Save() == (Saved{"3,0", 9, 3, 1}));
    assert(records.HeldCount() == 2 && records.ShownCount() == 0 && !records.UnreadShown() && !records.MarkRead());

    records.Reach(2);
    records.Landing(2);
    assert(records.HeldCount() == 0 && records.ShownCount() == 2 && records.UnreadShown());
    // No record line on a first run.
    auto line = records.Next();
    assert(line && line->kind == Line::Kind::Rule && line->rule == Rule::RunRoomRingsAlarm && line->seconds == 4.f);
    line = records.Next();
    assert(line && line->rule == Rule::ComesToSound && !records.Next());
    records.Learn(Rule::CloseDoors);
    assert(records.MarkRead() && !records.MarkRead() && !records.UnreadShown() && records.Save().unread == 4);
}

static void Records() {
    RunRecords records;
    records.Load({"", 0, 3, 3});
    records.BeginRun();
    assert(records.AtRunStart() == 3 && !records.Reach(2));
    records.Landing(2);
    auto line = records.Next();
    assert(line && line->kind == Line::Kind::Record && line->floor == 2 && line->record == 3 && line->seconds == 3.f);
    records.Reach(3);
    records.Landing(3);
    assert(records.Next()->kind == Line::Kind::Record);
    // Deeper than it stood when the run began, on every floor from there on.
    for (int floor = 4; floor <= 5; ++floor) {
        assert(records.Reach(floor));
        records.Landing(floor);
        line = records.Next();
        assert(line && line->kind == Line::Kind::NewRecord && line->floor == floor && line->record == 3);
    }
    records.BeginRun();
    assert(records.AtRunStart() == 5);
}

static void Catches() {
    RunRecords records;
    records.Load({"", 0, 3, 2});
    records.BeginRun();
    assert(!records.Caught(false));
    records.Learn(Rule::MakesItsRounds);
    records.Landing(1);
    assert(records.Queued() == 1);
    // The card says the last one learned, the others come out without a word.
    records.Learn(Rule::CloseDoors);
    assert(records.Caught(true) == Rule::ComesToSound && records.Queued() == 0 && records.HeldCount() == 0);
    assert(!records.Caught(true));
}

static void Stored() {
    RunRecords records;
    // Unknown and doubled numbers are left out, unread ones it does not know as well.
    assert(!records.Load({"4,0,x,99,0,,3", 1 << 4 | 1 << 7, 3, 6}));
    assert(records.Save() == (Saved{"4,0,3", 1 << 4, 3, 6}) && records.UnreadShown() && records.HasRecord());
    // New words put the dot back once, on the rules that changed and are known.
    assert(records.Load({"4,0,3", 0, 0, 6}) && records.Save() == (Saved{"4,0,3", 1 << 4, 3, 6}));
    const auto saved = records.Save();
    RunRecords again;
    assert(!again.Load(saved) && again.Save() == saved && again.Learned() == records.Learned());
    assert(!again.Load({}) || again.Save().words == 3);
}

static void EveryRuleHasItsWords() {
    std::set<std::string> words;
    for (int rule = 0; rule < RuleCount; ++rule) words.insert(Words(Rule(rule)));
    assert(words.size() == RuleCount);
}

int main() {
    Learning();
    Records();
    Catches();
    Stored();
    EveryRuleHasItsWords();
    std::cout << "Run records: learning, records, catches and storage passed\n";
}
