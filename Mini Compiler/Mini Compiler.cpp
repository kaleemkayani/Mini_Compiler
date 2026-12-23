// Mini Compiler - 4 rules
// 1) int x = expr;  2) x = expr;  3) print expr;  4) if (expr > expr) statement
#include <algorithm>
#include <cctype>
#include <iostream>
#include <map>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>
using namespace std;

struct Quad { string op, a, b, r; };          // three address code

void fail(const string& msg) { throw runtime_error(msg); }
bool isNum(const string& s) { return !s.empty() && (isdigit((unsigned char)s[0]) || (s[0] == '-' && s.size() > 1)); }

// ---------- Output formatting ----------
void title(const string& text) {
    cout << "\n" << string(52, '=') << "\n  " << text << "\n" << string(52, '=') << "\n";
}
void table(const vector<string>& head, const vector<vector<string>>& rows) {
    vector<size_t> w;
    for (const string& h : head) w.push_back(h.size());
    for (const auto& r : rows)
        for (size_t c = 0; c < r.size(); c++) w[c] = max(w[c], r[c].size());
    auto border = [&]() {
        cout << "+";
        for (size_t n : w) cout << string(n + 2, '-') << "+";
        cout << "\n";
    };
    auto row = [&](const vector<string>& r) {
        cout << "|";
        for (size_t c = 0; c < r.size(); c++) cout << " " << r[c] << string(w[c] - r[c].size(), ' ') << " |";
        cout << "\n";
    };
    border(); row(head); border();
    for (const auto& r : rows) row(r);
    border();
}
string tokenType(const string& s) {
    if (s == "int" || s == "print" || s == "if") return "Keyword";
    if (isdigit((unsigned char)s[0])) return "Number";
    if (isalpha((unsigned char)s[0]) || s[0] == '_') return "Identifier";
    if (s == "(" || s == ")" || s == ";") return "Punctuation";
    return "Operator";
}

// ---------- Phase 1: Lexical Analysis ----------
vector<string> lexer(const string& src, vector<int>& lines) {
    int line = 1;
    vector<string> t;
    for (size_t i = 0; i < src.size();) {
        unsigned char c = src[i];
        if (isspace(c)) { if (c == '\n') line++; i++; continue; }
        size_t j = i + 1;
        if (isdigit(c)) while (j < src.size() && isdigit((unsigned char)src[j])) j++;
        else if (isalpha(c) || c == '_') while (j < src.size() && (isalnum((unsigned char)src[j]) || src[j] == '_')) j++;
        else if (string("+-*/=<>();").find(c) == string::npos) fail(string("Lexical Error: invalid character ") + (char)c);
        t.push_back(src.substr(i, j - i));
        lines.push_back(line);
        i = j;
    }
    return t;
}
bool isId(const string& s) {
    return !s.empty() && (isalpha((unsigned char)s[0]) || s[0] == '_') && s != "int" && s != "print" && s != "if";
}

// Parse tree node: place = where the value is, label and kids = the tree
struct E { string place, label; vector<E> kids; };
E node(const string& label, const vector<E>& kids, const string& place = "") { return E{place, label, kids}; }
E leaf(const string& v) { return E{v, v, {}}; }

// Draws a tree from top to bottom. mid = column of the root
struct Box { vector<string> lines; size_t width, mid; };
Box draw(const E& n) {
    size_t len = n.label.size();
    if (n.kids.empty()) return Box{{n.label}, len, len / 2};
    vector<Box> boxes;
    for (const E& kid : n.kids) boxes.push_back(draw(kid));

    size_t gap = 3;                                     // keep branches clear of the parent name
    if (boxes.size() > 1) {
        size_t span = boxes[0].width - boxes[0].mid + gap + boxes.back().mid;
        if (span < len + 3) gap += len + 3 - span;
    }
    vector<string> body;
    vector<size_t> mids;
    size_t width = 0;
    for (const Box& c : boxes) {                        // put children side by side
        size_t start = mids.empty() ? 0 : width + gap;
        if (body.size() < c.lines.size()) body.resize(c.lines.size());
        for (size_t r = 0; r < body.size(); r++) {
            body[r].resize(start, ' ');
            if (r < c.lines.size()) body[r] += c.lines[r];
        }
        mids.push_back(start + c.mid);
        width = start + c.width;
    }
    size_t mid = (mids.front() + mids.back()) / 2, half = len / 2;
    size_t shift = half > mid ? half - mid : 0;
    mid += shift;
    for (size_t& m : mids) m += shift;
    for (string& line : body) line = string(shift, ' ') + line;
    width = max(width + shift, mid - half + len);

    string top(width, ' '), branch(width, ' ');
    size_t left = mid - half, right = left + len;
    for (size_t m : mids) {
        if (mids.size() == 1) branch[m] = '|';
        else if (m < mid) { branch[m + 1] = '/'; for (size_t k = m + 2; k < left; k++) top[k] = '_'; }
        else if (m > mid) { branch[m - 1] = '\\'; for (size_t k = right; k + 1 < m; k++) top[k] = '_'; }
        else branch[m] = '|';
    }
    top.replace(left, len, n.label);
    vector<string> out = {top, branch};
    out.insert(out.end(), body.begin(), body.end());
    return Box{out, width, mid};
}

// ---------- Phase 2, 3, 4: Syntax + Semantic + Intermediate Code ----------
// The parser checks each rule and generates TAC at the same time
struct Parser {
    vector<string> t;
    vector<int> lines;            // line number of each token
    map<string, int> declLine;    // line where each variable is declared
    size_t i = 0;
    int temps = 0, labels = 0;
    set<string> symbols;
    vector<Quad> code;
    vector<E> trees;              // parse tree of each statement
    vector<string> checks;        // record of semantic checks

    string peek() { return i < t.size() ? t[i] : ""; }
    string take() { if (i >= t.size()) fail("Syntax Error: code is incomplete"); return t[i++]; }
    void expect(const string& w) { string g = take(); if (g != w) fail("Syntax Error: expected '" + w + "', found '" + g + "'"); }
    void declared(const string& n) { if (!symbols.count(n)) fail("Semantic Error: '" + n + "' is not declared"); checks.push_back("'" + n + "' is declared - OK"); }

    string emit(const string& op, const string& a, const string& b) {
        string r = "_t" + to_string(++temps);
        code.push_back({op, a, b, r});
        return r;
    }
    E factor() {
        string v = take();
        if (v == "(") { E e = expr(); expect(")"); return e; }
        if (isNum(v)) { if (v.size() > 9) fail("Error: number is too large"); return leaf(v); }
        if (!isId(v)) fail("Syntax Error: expected a number or variable, found '" + v + "'");
        declared(v);
        return leaf(v);
    }
    E binary(const string& op, const E& a, const E& b) {
        return node(op, {a, b}, emit(op, a.place, b.place));
    }
    E term() {
        E a = factor();
        while (peek() == "*" || peek() == "/") { string op = take(); E b = factor(); a = binary(op, a, b); }
        return a;
    }
    E expr() {
        E a = term();
        while (peek() == "+" || peek() == "-") { string op = take(); E b = term(); a = binary(op, a, b); }
        return a;
    }
    E statement(bool insideIf = false) {
        if (peek() == "int") {                       // Rule 1
            if (insideIf) fail("Semantic Error: declaration is not allowed inside if");
            take();
            string n = take();
            if (!isId(n)) fail("Syntax Error: expected a variable name");
            expect("=");
            E v = expr(); expect(";");
            if (!symbols.insert(n).second) fail("Semantic Error: '" + n + "' is declared twice");
            declLine[n] = lines[i - 1];
            checks.push_back("'" + n + "' is declared for the first time - OK");
            code.push_back({"=", v.place, "", n});
            return node("=", {leaf("int " + n), v});
        }
        if (peek() == "print") {                     // Rule 3
            take();
            E v = expr(); expect(";");
            code.push_back({"print", v.place, "", ""});
            return node("print", {v});
        }
        if (peek() == "if") {                        // Rule 4
            take(); expect("(");
            E a = expr();
            string op = take();
            if (op != "<" && op != ">") fail("Syntax Error: expected < or > in if");
            E b = expr(); expect(")");
            E cond = binary(op, a, b);
            string end = "L" + to_string(++labels);
            code.push_back({"ifFalse", cond.place, "", end});
            E body = statement(true);
            code.push_back({"label", "", "", end});
            return node("if", {cond, body});
        }
        string n = take();                           // Rule 2
        if (!isId(n)) fail("Syntax Error: invalid statement '" + n + "'");
        declared(n);
        expect("=");
        E v = expr(); expect(";");
        code.push_back({"=", v.place, "", n});
        return node("=", {leaf(n), v});
    }
};

long long calc(const string& op, long long a, long long b) {
    if (op == "+") return a + b;
    if (op == "-") return a - b;
    if (op == "*") return a * b;
    if (op == "<") return a < b;
    if (op == ">") return a > b;
    if (b == 0) fail("Error: cannot divide by zero");
    return a / b;
}
bool isMath(const string& op) { return op.size() == 1 && string("+-*/<>").find(op) != string::npos; }

// ---------- Phase 5: Optimization (Constant Folding) ----------
vector<Quad> optimize(const vector<Quad>& code) {
    map<string, string> known;
    vector<Quad> out;
    for (Quad q : code) {
        if (known.count(q.a)) q.a = known[q.a];
        if (known.count(q.b)) q.b = known[q.b];
        if (isMath(q.op) && isNum(q.a) && isNum(q.b))
            known[q.r] = to_string(calc(q.op, stoll(q.a), stoll(q.b)));
        else out.push_back(q);
    }
    return out;
}

// ---------- Phase 6: Target Code Generation ----------
void target(const vector<Quad>& code) {
    map<string, string> names = {{"+", "ADD"}, {"-", "SUB"}, {"*", "MUL"}, {"/", "DIV"}, {"<", "CMPLT"}, {">", "CMPGT"}};
    for (const Quad& q : code) {
        if (q.op == "=") cout << "MOV R1, " << q.a << "\nMOV " << q.r << ", R1\n";
        else if (q.op == "print") cout << "OUT " << q.a << "\n";
        else if (q.op == "ifFalse") cout << "JZ " << q.a << ", " << q.r << "\n";
        else if (q.op == "label") cout << q.r << ":\n";
        else cout << "MOV R1, " << q.a << "\n" << names[q.op] << " R1, " << q.b << "\nMOV " << q.r << ", R1\n";
    }
}

// ---------- Run ----------
void run(const vector<Quad>& code) {
    map<string, long long> mem;
    map<string, size_t> labels;
    for (size_t i = 0; i < code.size(); i++) if (code[i].op == "label") labels[code[i].r] = i;
    auto val = [&](const string& x) { return isNum(x) ? stoll(x) : mem[x]; };
    for (size_t pc = 0; pc < code.size(); pc++) {
        const Quad& q = code[pc];
        if (q.op == "=") mem[q.r] = val(q.a);
        else if (q.op == "print") cout << val(q.a) << "\n";
        else if (q.op == "ifFalse") { if (!val(q.a)) pc = labels[q.r]; }
        else if (q.op != "label") mem[q.r] = calc(q.op, val(q.a), val(q.b));
    }
}

void show(const string& heading, const vector<Quad>& code) {
    title(heading);
    vector<vector<string>> rows;
    for (const Quad& q : code) {
        string text;
        if (q.op == "=") text = q.r + " = " + q.a;
        else if (q.op == "print") text = "print " + q.a;
        else if (q.op == "ifFalse") text = "ifFalse " + q.a + " goto " + q.r;
        else if (q.op == "label") text = q.r + ":";
        else text = q.r + " = " + q.a + " " + q.op + " " + q.b;
        rows.push_back({to_string(rows.size() + 1), text});
    }
    table({"No", "Instruction"}, rows);
}

void report(const Parser& p) {
    title("PHASE 2: SYNTAX ANALYSIS (Parse Tree)");
    if (!p.trees.empty()) {                         // one tree for the whole program
        cout << "\n";
        for (const string& line : draw(node("Program", p.trees)).lines) cout << "  " << line << "\n";
    }
    title("PHASE 3: SEMANTIC ANALYSIS");
    for (const string& c : p.checks) cout << "  " << c << "\n";
    cout << "\n  Symbol Table\n";
    vector<vector<string>> rows;
    for (const auto& d : p.declLine) rows.push_back({d.first, "int", to_string(d.second)});
    table({"Name", "Type", "Declared at line"}, rows);
}

void compileAndRun(const string& src) {
    try {
        Parser p;
        p.t = lexer(src, p.lines);
        if (p.t.empty()) { cout << "Write some code first, then type 'run'.\n"; return; }
        title("PHASE 1: LEXICAL ANALYSIS (Tokens)");
        vector<vector<string>> rows;
        for (size_t k = 0; k < p.t.size(); k++)
            rows.push_back({to_string(k + 1), p.t[k], tokenType(p.t[k]), to_string(p.lines[k])});
        table({"No", "Lexeme", "Token Type", "Line"}, rows);
        try {
            while (p.i < p.t.size()) p.trees.push_back(p.statement());
        } catch (const exception&) {
            report(p);       // show the work done before the error
            throw;
        }
        report(p);
        show("PHASE 4: INTERMEDIATE CODE (Three Address Code)", p.code);
        vector<Quad> opt = optimize(p.code);
        show("PHASE 5: CODE OPTIMIZATION", opt);
        title("PHASE 6: TARGET CODE GENERATION");
        target(opt);
        title("PROGRAM OUTPUT");
        run(opt);
    } catch (const exception& e) {
        cout << "\n" << e.what() << "\n";
    }
}

int main() {
    title("                 MINI COMPILER");
    cout << "Write your code. Type 'run' to execute, 'exit' to quit.\n";
    string line, src;
    int n = 1;
    while (true) {
        cout << n << " | ";
        if (!getline(cin, line) || line == "exit") break;
        if (line == "run") { compileAndRun(src); src.clear(); n = 1; cout << "\n"; }
        else { src += line + "\n"; n++; }
    }
}