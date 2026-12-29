/* which pictures belong to which scene; rule: counts for the decision rule in GATES.md */
static const struct { const char* name; long from, to; bool rule; } scenes[] = {
    {"title screen", 400, 2500, false}, {"first cutscenes", 3000, 14000, false}, {"later cutscenes", 14900, 17400, false},
    {"A: Tram Common", 18400, 22400, true}, {"  standing", 18400, 20990, false}, {"  walking", 21000, 22390, false}, {"B: fight", 22800, 26800, true},
};
