#include <iostream>
#include <print>
#include <string>
#include <fstream>
#include <optional>
#include <vector>
#include <map>
#include <unordered_map>
#include <memory>

std::optional<std::string> loadString(const std::string& path) {
    std::ifstream file(path, std::ios::binary);

    if (!file) {
        return std::nullopt;
    }

    return std::string(
        std::istreambuf_iterator<char>(file),
        std::istreambuf_iterator<char>()
    );
}

using std::print;
using std::string;
using std::vector;
using std::map;
using std::unordered_map;
using std::unique_ptr;
using std::pair;

using optstring = std::optional<std::string>;

/*
usage:

basic.exe <source>.bas: RUN
basic.exe with no args: REPL
*/
enum TokenType {
    unknown,
    statement,
    identifier,
    literal,
    number,
    op,
    newline,
    comma,
    lbrace,
    rbrace
};

struct Token {
    TokenType type = TokenType::unknown;
    string value = "";
};

enum class NodeType {
    number,
    identifier,
    binary,
    function
};

struct Node {
    NodeType type;
    string value;
    unique_ptr<Node> left;
    unique_ptr<Node> right;
};

class ExpressionParser {
    vector<Token>& tokens;
    size_t pos = 0;

    bool end() {
        return pos >= tokens.size();
    }

    Token& peek() {
        return tokens[pos];
    }

    std::unique_ptr<Node> parsePrimary() {
        if (end()) {
            return nullptr;
        }

        Token& token = peek();

        if (token.type == TokenType::number) {
            pos++;

            return std::make_unique<Node>(
                Node{
                    NodeType::number,
                    token.value
                }
            );
        }

        if (token.type == TokenType::identifier) {
            string name = token.value;
            pos++;

            // Function call
            if (!end() && peek().type == TokenType::lbrace) {
                pos++;

                auto argument = parseExpression();

                if (
                    !argument ||
                    end() ||
                    peek().type != TokenType::rbrace
                    ) {
                    return nullptr;
                }

                pos++;

                return std::make_unique<Node>(
                    Node{
                        NodeType::function,
                        name,
                        std::move(argument)
                    }
                );
            }

            return std::make_unique<Node>(
                Node{
                    NodeType::identifier,
                    name
                }
            );
        }

        // (expression)
        if (token.type == TokenType::lbrace) {
            pos++;

            auto expression = parseExpression();

            if (
                !expression ||
                end() ||
                peek().type != TokenType::rbrace
                ) {
                return nullptr;
            }

            pos++;
            return expression;
        }

        return nullptr;
    }

    std::unique_ptr<Node> parsePower() {
        auto left = parsePrimary();

        if (end()) {
            return left;
        }

        if (peek().type == TokenType::op && peek().value == "^") {
            string op = peek().value;
            pos++;

            // ^ は右結合
            auto right = parsePower();

            return std::make_unique<Node>(
                Node{
                    NodeType::binary,
                    op,
                    std::move(left),
                    std::move(right)
                }
            );
        }

        return left;
    }

    std::unique_ptr<Node> parseTerm() {
        auto left = parsePower();

        while (!end()) {
            Token& token = peek();

            if (token.type != TokenType::op) {
                break;
            }

            if (token.value != "*" && token.value != "/") {
                break;
            }

            string op = token.value;
            pos++;

            auto right = parsePower();

            left = std::make_unique<Node>(
                Node{
                    NodeType::binary,
                    op,
                    std::move(left),
                    std::move(right)
                }
            );
        }

        return left;
    }

    std::unique_ptr<Node> parseExpression() {
        auto left = parseTerm();

        while (!end()) {
            Token& token = peek();

            if (token.type != TokenType::op) {
                break;
            }

            if (token.value != "+" && token.value != "-") {
                break;
            }

            string op = token.value;
            pos++;

            auto right = parseTerm();

            left = std::make_unique<Node>(
                Node{
                    NodeType::binary,
                    op,
                    std::move(left),
                    std::move(right)
                }
            );
        }

        return left;
    }

public:
    ExpressionParser(vector<Token>& tokens, size_t pos)
        : tokens(tokens), pos(pos) {
    }

    std::unique_ptr<Node> parse() {
        return parseExpression();
    }
};

class Machine {
    map<int, vector<Token>> program = {};
    unordered_map<string, double> variables = {};
    vector<int> forStateStack = {};
    vector<double> data;
    size_t dataPos = 0;
    unordered_map<string, pair<string, unique_ptr<Node>>> functions;
    vector<map<int, vector<Token>>::iterator> gosubStack = {};

    // int programCounter = 0;
    map<int, vector<Token>>::iterator programIt;

    double evaluate(
        Node& node,
        const unordered_map<string, double>* locals = nullptr
    ) {
        if (node.type == NodeType::number) {
            return std::stod(node.value);
        }

        if (node.type == NodeType::identifier) {
            if (locals != nullptr) {
                auto it = locals->find(node.value);

                if (it != locals->end()) {
                    return it->second;
                }
            }

            return variables[node.value];
        }

        if (node.type == NodeType::function) {
            double arg = evaluate(*node.left, locals);

            if (node.value == "SIN") {
                return std::sin(arg);
            }
            if (node.value == "COS") {
                return std::cos(arg);
            }
            if (node.value == "TAN") {
                return std::tan(arg);
            }
            if (node.value == "SQR") {
                return std::sqrt(arg);
            }
            if (node.value == "EXP") {
                return std::exp(arg);
            }
            if (node.value == "LOG") {
                return std::log(arg);
            }
            if (node.value == "ABS") {
                return std::abs(arg);
            }
            if (node.value == "ATN") {
                return std::atan(arg);
            }
            if (node.value == "INT") {
                return std::floor(arg);
            }

            auto it = functions.find(node.value);

            if (it == functions.end()) {
                print("ERROR: function '{}' was not found.\n", node.value);
                std::exit(1);
            }

            auto& [parameter, body] = it->second;

            unordered_map<string, double> functionLocals = {};
            functionLocals[parameter] = arg;

            return evaluate(*body, &functionLocals);
        }

        double left = evaluate(*node.left, locals);
        double right = evaluate(*node.right, locals);

        if (node.value == "+") {
            return left + right;
        }
        if (node.value == "-") {
            return left - right;
        }
        if (node.value == "*") {
            return left * right;
        }
        if (node.value == "/") {
            return left / right;
        }
        if (node.value == "^") {
            return std::pow(left, right);
        }

        return 0;
    }
    
public:
    bool isStatement(const string& value) {
        return value == "LET" // ✓
            || value == "PRINT" // ✓
            || value == "INPUT" // ✓
            || value == "IF" // ✓
            || value == "THEN" // ✓
            || value == "GOTO" // ✓
            || value == "FOR" // ✓
            || value == "TO" // ✓
            || value == "STEP" // ✓
            || value == "NEXT" // ✓
            || value == "READ" // ✓
            || value == "DATA" // ✓
            || value == "REM" // ✓
            || value == "END" // ✓
            || value == "DEF" // ✓
            || value == "GOSUB" // ✓
            || value == "RETURN" // ✓
            || value == "STOP"; // ✓
    }

    vector<Token> lex(string& line) {
        vector<Token> tokens = {};
        int readpos = 0;

        while (readpos < line.size()) {
            char c = line[readpos];

            if (c == '\n') {
                tokens.push_back({ TokenType::newline, "\n" });
                readpos++;
                continue;
            }

            if (c == ' ' || c == '\t' || c == '\r') {
                readpos++;
                continue;
            }

            if (c == ',') {
                tokens.push_back({ TokenType::comma, "," });
                readpos++;
                continue;
            }

            if (c == '(') {
                tokens.push_back({ TokenType::lbrace, "(" });
                readpos++;
                continue;
            }

            if (c == ')') {
                tokens.push_back({ TokenType::rbrace, ")" });
                readpos++;
                continue;
            }

            if (std::isdigit(c) || c == '.') {
                string buff = "";
                bool hasDot = false;
                bool invalid = false;
                int mantissaDigits = 0;

                // Mantissa
                while (readpos < line.size()) {
                    c = line[readpos];

                    if (std::isdigit(c)) {
                        mantissaDigits++;

                        if (mantissaDigits > 9) {
                            invalid = true;
                        }

                        buff += c;
                        readpos++;
                        continue;
                    }

                    if (c == '.') {
                        if (hasDot) {
                            invalid = true;
                        }

                        hasDot = true;
                        buff += c;
                        readpos++;
                        continue;
                    }

                    break;
                }

                if (mantissaDigits == 0) {
                    invalid = true;
                }

                // Spaces before E are allowed.
                int epos = readpos;

                while (epos < line.size() &&
                    (line[epos] == ' ' || line[epos] == '\t')) {
                    epos++;
                }

                if (epos < line.size() && line[epos] == 'E') {
                    int exponentPos = epos + 1;

                    while (exponentPos < line.size() &&
                        (line[exponentPos] == ' ' || line[exponentPos] == '\t')) {
                        exponentPos++;
                    }

                    if (exponentPos < line.size() &&
                        (line[exponentPos] == '+' || line[exponentPos] == '-')) {
                        exponentPos++;
                    }

                    if (exponentPos < line.size() &&
                        std::isdigit(line[exponentPos])) {
                        buff += 'E';
                        readpos = epos + 1;

                        while (readpos < line.size() &&
                            (line[readpos] == ' ' || line[readpos] == '\t')) {
                            readpos++;
                        }

                        if (readpos < line.size() &&
                            (line[readpos] == '+' || line[readpos] == '-')) {
                            buff += line[readpos];
                            readpos++;
                        }

                        while (readpos < line.size() &&
                            std::isdigit(line[readpos])) {
                            buff += line[readpos];
                            readpos++;
                        }
                    }
                }

                if (invalid) {
                    tokens.push_back({ TokenType::unknown, buff });
                }
                else {
                    tokens.push_back({ TokenType::number, buff });
                }

                continue;
            }

            if (c == '"') {
                string buff = "";
                readpos++;

                while (readpos < line.size() && line[readpos] != '"') {
                    buff += line[readpos];
                    readpos++;
                }

                if (readpos < line.size()) {
                    readpos++;
                }

                tokens.push_back({ TokenType::literal, buff });
                continue;
            }

            if (std::isalpha(c)) {
                string buff = "";

                while (readpos < line.size()) {
                    c = line[readpos];

                    if (!std::isalnum(c)) {
                        break;
                    }

                    buff += c;
                    readpos++;
                }

                if (isStatement(buff)) {
                    tokens.push_back({ TokenType::statement, buff });
                }
                else {
                    tokens.push_back({ TokenType::identifier, buff });
                }

                continue;
            }

            if (
                c == '+' ||
                c == '-' ||
                c == '*' ||
                c == '/' ||
                c == '^' ||
                c == '=' ||
                c == '<' ||
                c == '>'
                ) {
                string buff = "";
                buff += c;
                readpos++;

                if (readpos < line.size()) {
                    char next = line[readpos];

                    if (
                        (c == '<' && next == '=') ||
                        (c == '>' && next == '=') ||
                        (c == '<' && next == '>')
                        ) {
                        buff += next;
                        readpos++;
                    }
                }

                tokens.push_back({ TokenType::op, buff });
                continue;
            }

            tokens.push_back({ TokenType::unknown, string(1, c) });
            readpos++;
        }

        return tokens;
    }

    void execute(vector<Token>& tokens) {
        string state = "";
        
        if (tokens.empty()) {
            print("WARNING: tokens are empty.\n");
            goto next;
        }

        if (tokens[0].type != TokenType::statement) {
            print("ERROR: unhuman statement.\n");
            goto next;
        }

        state = tokens[0].value;

        if (state == "LET") {
            if (tokens.size() < 4) {
                print("ERROR: invalid LET statement.\n");
                std::exit(1);
            }

            if (tokens[1].type != TokenType::identifier) {
                print("ERROR: identifier was not found.\n");
                std::exit(1);
            }

            if (tokens[2].type != TokenType::op || tokens[2].value != "=") {
                print("ERROR: '=' was not found.\n");
                std::exit(1);
            }

            string name = tokens[1].value;

            ExpressionParser parser(tokens, 3);
            auto ast = parser.parse();

            if (!ast) {
                print("ERROR: invalid expression.\n");
                std::exit(1);
            }

            variables[name] = evaluate(*ast);
        }
        else if (state == "GOTO") {
            if (tokens.size() < 2) {
                print("ERROR: invalid GOTO statement.\n");
                std::exit(1);
            }

            int line = stoi(tokens[1].value);
            auto it = program.find(line);

            if (it == program.end()) {
                print("ERROR: line {} was not found.\n", line);
                std::exit(1);
            }

            programIt = it;
            // programCounter = line;
            return; // do not move forward!
        }
        else if (state == "PRINT") {
            if (tokens.size() == 1) {
                print("\n");
                goto next;
            }

            size_t begin = 1;

            while (begin < tokens.size()) {
                size_t end = begin;

                while (
                    end < tokens.size() &&
                    tokens[end].type != TokenType::comma
                    ) {
                    end++;
                }

                if (end == begin) {
                    print("ERROR: invalid PRINT statement.\n");
                    std::exit(1);
                }

                if (
                    end - begin == 1 &&
                    tokens[begin].type == TokenType::literal
                    ) {
                    print("{}", tokens[begin].value);
                }
                else {
                    vector<Token> expression(
                        tokens.begin() + begin,
                        tokens.begin() + end
                    );

                    ExpressionParser parser(expression, 0);
                    auto ast = parser.parse();

                    if (!ast) {
                        print("ERROR: invalid expression.\n");
                        std::exit(1);
                    }

                    print("{}", evaluate(*ast));
                }

                begin = end + 1;

                if (end < tokens.size()) {
                    print(" ");
                }
            }

            print("\n");
        }
        else if (state == "FOR") {
            if (tokens.size() < 6) {
                print("ERROR: invalid FOR statement.\n");
                std::exit(1);
            }

            if (tokens[1].type != TokenType::identifier ||
                tokens[1].value.size() != 1) {
                print("ERROR: invalid FOR variable.\n");
                std::exit(1);
            }

            if (tokens[2].type != TokenType::op ||
                tokens[2].value != "=") {
                print("ERROR: '=' was not found.\n");
                std::exit(1);
            }

            size_t toPos = 0;

            for (size_t i = 3; i < tokens.size(); i++) {
                if (tokens[i].value == "TO") {
                    toPos = i;
                    break;
                }
            }

            if (toPos == 0) {
                print("ERROR: TO was not found.\n");
                std::exit(1);
            }

            string name = tokens[1].value;

            ExpressionParser parser(tokens, 3);
            auto ast = parser.parse();

            if (!ast) {
                print("ERROR: invalid FOR expression.\n");
                std::exit(1);
            }

            variables[name] = evaluate(*ast);

            forStateStack.push_back(programIt->first);
        }
        else if (state == "NEXT") {
            if (tokens.size() < 2 || forStateStack.empty()) {
                print("ERROR: invalid NEXT statement.\n");
                std::exit(1);
            }

            int forLine = forStateStack.back();
            auto forIt = program.find(forLine);

            if (forIt == program.end()) {
                print("ERROR: FOR statement was not found.\n");
                std::exit(1);
            }

            vector<Token>& forTokens = forIt->second;
            string name = forTokens[1].value;

            if (tokens[1].value != name) {
                print("ERROR: NEXT variable does not match FOR.\n");
                std::exit(1);
            }

            size_t toPos = 0;
            size_t stepPos = 0;

            for (size_t i = 3; i < forTokens.size(); i++) {
                if (forTokens[i].value == "TO") {
                    toPos = i;
                }
                else if (forTokens[i].value == "STEP") {
                    stepPos = i;
                }
            }

            ExpressionParser endParser(forTokens, toPos + 1);
            auto endAst = endParser.parse();

            if (!endAst) {
                print("ERROR: invalid TO expression.\n");
                std::exit(1);
            }

            double end = evaluate(*endAst);
            double step = 1;

            if (stepPos != 0) {
                ExpressionParser stepParser(forTokens, stepPos + 1);
                auto stepAst = stepParser.parse();

                if (!stepAst) {
                    print("ERROR: invalid STEP expression.\n");
                    std::exit(1);
                }

                step = evaluate(*stepAst);
            }

            variables[name] += step;

            if (
                (step > 0 && variables[name] <= end) ||
                (step < 0 && variables[name] >= end)
                ) {
                programIt = forIt;
                programIt++;
                return;
            }

            forStateStack.pop_back();
        }
        else if (state == "READ") {
            if (tokens.size() < 2) {
                print("ERROR: invalid READ statement.\n");
                std::exit(1);
            }

            for (size_t i = 1; i < tokens.size(); i++) {
                if (tokens[i].type != TokenType::identifier) {
                    continue;
                }

                if (dataPos >= data.size()) {
                    print("ERROR: out of DATA.\n");
                    std::exit(1);
                }

                variables[tokens[i].value] = data[dataPos];
                dataPos++;
            }
        }
        else if (state == "IF") {
            size_t comparePos = 0;
            size_t thenPos = 0;

            for (size_t i = 1; i < tokens.size(); i++) {
                if (
                    tokens[i].type == TokenType::op &&
                    (
                        tokens[i].value == "=" ||
                        tokens[i].value == "<>" ||
                        tokens[i].value == "<" ||
                        tokens[i].value == ">" ||
                        tokens[i].value == "<=" ||
                        tokens[i].value == ">="
                        )
                    ) {
                    comparePos = i;
                    break;
                }
            }

            for (size_t i = comparePos + 1; i < tokens.size(); i++) {
                if (tokens[i].value == "THEN") {
                    thenPos = i;
                    break;
                }
            }

            if (
                comparePos == 0 ||
                thenPos == 0 ||
                thenPos + 1 >= tokens.size()
                ) {
                print("ERROR: invalid IF statement.\n");
                std::exit(1);
            }

            if (tokens[thenPos + 1].type != TokenType::number) {
                print("ERROR: line number was not found after THEN.\n");
                std::exit(1);
            }

            vector<Token> leftTokens(
                tokens.begin() + 1,
                tokens.begin() + comparePos
            );

            vector<Token> rightTokens(
                tokens.begin() + comparePos + 1,
                tokens.begin() + thenPos
            );

            ExpressionParser leftParser(leftTokens, 0);
            ExpressionParser rightParser(rightTokens, 0);

            auto leftAst = leftParser.parse();
            auto rightAst = rightParser.parse();

            if (!leftAst || !rightAst) {
                print("ERROR: invalid IF expression.\n");
                std::exit(1);
            }

            double left = evaluate(*leftAst);
            double right = evaluate(*rightAst);
            string op = tokens[comparePos].value;

            bool result = false;

            if (op == "=") {
                result = left == right;
            }
            else if (op == "<>") {
                result = left != right;
            }
            else if (op == "<") {
                result = left < right;
            }
            else if (op == ">") {
                result = left > right;
            }
            else if (op == "<=") {
                result = left <= right;
            }
            else if (op == ">=") {
                result = left >= right;
            }

            if (result) {
                int line = stoi(tokens[thenPos + 1].value);
                auto it = program.find(line);

                if (it == program.end()) {
                    print("ERROR: line {} was not found.\n", line);
                    std::exit(1);
                }

                programIt = it;
                return;
            }
        }
        else if (state == "DEF") {
            if (
                tokens.size() < 7 ||
                tokens[1].type != TokenType::identifier ||
                tokens[2].type != TokenType::lbrace ||
                tokens[3].type != TokenType::identifier ||
                tokens[4].type != TokenType::rbrace ||
                tokens[5].type != TokenType::op ||
                tokens[5].value != "="
                ) {
                print("ERROR: invalid DEF statement.\n");
                std::exit(1);
            }

            string name = tokens[1].value;
            string parameter = tokens[3].value;

            ExpressionParser parser(tokens, 6);
            auto ast = parser.parse();

            if (!ast) {
                print("ERROR: invalid function expression.\n");
                std::exit(1);
            }

            functions[name] = {
                parameter,
                std::move(ast)
            };
        }
        else if (state == "INPUT") {
            if (tokens.size() < 2) {
                print("ERROR: invalid INPUT statement.\n");
                print("NOTE: input must be a number(double).\n");
                std::exit(1);
            }

            for (size_t i = 1; i < tokens.size(); i++) {
                if (tokens[i].type != TokenType::identifier) {
                    continue;
                }

                double value = 0;

                print("{}=? ", tokens[i].value);

                if (!(std::cin >> value)) {
                    print("ERROR: invalid input.\n");
                    std::exit(1);
                }

                variables[tokens[i].value] = value;
            }
        }
        else if (state == "GOSUB") {
            if (tokens.size() < 2 || tokens[1].type != TokenType::number) {
                print("ERROR: invalid GOSUB statement.\n");
                std::exit(1);
            }

            int line = stoi(tokens[1].value);
            auto it = program.find(line);

            if (it == program.end()) {
                print("ERROR: line {} was not found.\n", line);
                std::exit(1);
            }

            auto returnIt = programIt;
            returnIt++;

            gosubStack.push_back(returnIt);

            programIt = it;
            return;
        }
        else if (state == "RETURN") {
            if (gosubStack.empty()) {
                print("ERROR: RETURN without GOSUB.\n");
                std::exit(1);
            }

            programIt = gosubStack.back();
            gosubStack.pop_back();
            return;
        }
        else if (state == "END" || state == "STOP") {
            // Don't they know, it's the end of the world~♪
            programIt = program.end();
            return;
        }
        else if (state == "DATA") {
            // already loaded.
        }
        else if (state == "REM") {
            // ignore it.
        }
        else {
            print("ERROR: unknown statement '{}'.\n", state);
            std::exit(1);
        }

        next:
        programIt++;
    }

    void interpret(string& src) {
        vector<Token> tokens = lex(src);
        vector<Token> order = {};
        vector<vector<Token>> tokenline = {};

        for (Token& t : tokens) {
            if (t.type == TokenType::newline) {
                if (!order.empty()) {
                    tokenline.push_back(order);
                    order.clear();
                }

                continue;
            }

            order.push_back(t);
        }

        if (!order.empty()) {
            tokenline.push_back(order);
        }

        for (vector<Token>& ts : tokenline) {
            if (ts.empty()) {
                continue;
            }

            if (ts[0].type != TokenType::number) {
                print("ERROR: line number was not found.\n");
                continue;
            }

            int lineNumber = std::stoi(ts[0].value);

            program[lineNumber] = vector<Token>(
                ts.begin() + 1,
                ts.end()
            );
        }

        if (program.empty()) {
            print("WARNING: program file is empty.");
            return;
        }

        data.clear();
        dataPos = 0;

        for (auto& [line, ts] : program) {
            if (ts.empty() || ts[0].value != "DATA") {
                continue;
            }

            for (size_t i = 1; i < ts.size(); i++) {
                if (ts[i].type == TokenType::number) {
                    data.push_back(stod(ts[i].value));
                    continue;
                }

                if (
                    ts[i].type == TokenType::op &&
                    ts[i].value == "-" &&
                    i + 1 < ts.size() &&
                    ts[i + 1].type == TokenType::number
                    ) {
                    data.push_back(-stod(ts[i + 1].value));
                    i++;
                }
            }
        }

        programIt = program.begin();
        // programCounter = programIt->first;

        while (programIt != program.end()) {
            execute(programIt->second);
        }
    }
};

int main(int argc, char* argv[]) {
    Machine machine = Machine();

    if (argc == 1) {
        print("BASIC interpreter v 0.001\n");
    }
    else if (argc == 2) {
        std::cout << "Run: " << argv[1] << '\n';
        optstring fstring = loadString(argv[1]);
        if (fstring.has_value()) {
            string str = fstring.value();
            machine.interpret(str);
        }
        else {
            print("ERROR: Could not open the file.\n");
        }
    }
    else {
        print("ERROR: arguments are too much.\n");
    }

    return 0;
}