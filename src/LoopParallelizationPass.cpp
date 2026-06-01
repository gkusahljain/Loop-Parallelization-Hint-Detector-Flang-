#include <algorithm>
#include <cstring>
#include <fstream>
#include <iostream>
#include <set>
#include <sstream>
#include <string>
#include <vector>

static std::string trim(const std::string &text) {
    size_t start = text.find_first_not_of(" \t\r\n");
    if (start == std::string::npos)
        return "";
    size_t end = text.find_last_not_of(" \t\r\n");
    return text.substr(start, end - start + 1);
}

static std::string removeLineComment(const std::string &line) {
    size_t pos = line.find("//");
    if (pos != std::string::npos)
        return line.substr(0, pos);
    pos = line.find('#');
    if (pos != std::string::npos)
        return line.substr(0, pos);
    return line;
}

static std::vector<std::string> splitOperands(const std::string &operandsText) {
    std::vector<std::string> result;
    std::string token;
    int depth = 0;

    for (char ch : operandsText) {
        if (ch == '(' || ch == '<' || ch == '[') {
            depth++;
        } else if (ch == ')' || ch == '>' || ch == ']') {
            depth = std::max(depth - 1, 0);
        }

        if (ch == ',' && depth == 0) {
            std::string trimmed = trim(token);
            if (!trimmed.empty())
                result.push_back(trimmed);
            token.clear();
        } else {
            token.push_back(ch);
        }
    }

    std::string trimmed = trim(token);
    if (!trimmed.empty())
        result.push_back(trimmed);

    return result;
}

struct LoopInfo {
    int number = 0;
    int storeCount = 0;
    bool repeatedWriteDetected = false;
    std::set<std::string> writeTargets;
    int bodyDepth = -1;
};

static void printLoopResult(const LoopInfo &loop) {
    std::cout << "Loop #" << loop.number << "\n";
    std::cout << "Stores Found: " << loop.storeCount << "\n";

    if (loop.repeatedWriteDetected) {
        std::cout << "Status: Not Safe\n";
        std::cout << "Reason: Repeated write target detected\n";
    } else {
        std::cout << "Status: Likely Parallelizable\n";
    }

    std::cout << "\n";
}

static std::vector<std::string> extractStoreTargets(const std::string &line) {
    std::vector<std::string> targets;
    size_t searchPos = 0;

    while (true) {
        size_t storePos = line.find("fir.store", searchPos);
        if (storePos == std::string::npos)
            break;

        size_t colonPos = line.find(':', storePos);
        std::string operandText;
        if (colonPos != std::string::npos) {
            operandText = line.substr(storePos + (sizeof("fir.store") - 1), colonPos - (storePos + (sizeof("fir.store") - 1)));
        } else {
            operandText = line.substr(storePos + (sizeof("fir.store") - 1));
        }

        auto operands = splitOperands(operandText);
        if (operands.size() >= 2) {
            targets.push_back(operands[1]);
        }

        searchPos = storePos + (sizeof("fir.store") - 1);
    }

    return targets;
}

int main(int argc, char **argv) {
    if (argc != 2) {
        std::cerr << "Usage: " << argv[0] << " <input.fir>\n";
        return 1;
    }

    std::ifstream input(argv[1]);
    if (!input.is_open()) {
        std::cerr << "Error: Could not open file '" << argv[1] << "'.\n";
        return 1;
    }

    std::string line;
    int currentDepth = 0;
    int loopCount = 0;
    bool pendingLoop = false;
    LoopInfo pendingLoopInfo;
    std::vector<LoopInfo> activeLoops;
    std::vector<LoopInfo> finishedLoops;

    while (std::getline(input, line)) {
        std::string codeLine = removeLineComment(line);
        std::string trimmedLine = trim(codeLine);
        if (trimmedLine.empty())
            continue;

        size_t searchPos = 0;
        while (true) {
            size_t loopPos = trimmedLine.find("fir.do_loop", searchPos);
            if (loopPos == std::string::npos)
                break;

            loopCount++;
            pendingLoop = true;
            pendingLoopInfo = LoopInfo{};
            pendingLoopInfo.number = loopCount;

            size_t bracePos = trimmedLine.find('{', loopPos + (sizeof("fir.do_loop") - 1));
            if (bracePos != std::string::npos) {
                pendingLoop = false;
                pendingLoopInfo.bodyDepth = currentDepth + 1;
                activeLoops.push_back(pendingLoopInfo);
            }

            searchPos = loopPos + strlen("fir.do_loop");
        }

        if (pendingLoop) {
            size_t bracePos = trimmedLine.find('{');
            if (bracePos != std::string::npos) {
                pendingLoop = false;
                pendingLoopInfo.bodyDepth = currentDepth + 1;
                activeLoops.push_back(pendingLoopInfo);
            }
        }

        if (!activeLoops.empty()) {
            auto targets = extractStoreTargets(trimmedLine);
            for (auto &target : targets) {
                for (auto &loop : activeLoops) {
                    loop.storeCount += 1;
                    if (loop.writeTargets.count(target)) {
                        loop.repeatedWriteDetected = true;
                    }
                    loop.writeTargets.insert(target);
                }
            }
        }

        int openCount = 0;
        int closeCount = 0;
        for (char ch : trimmedLine) {
            if (ch == '{')
                openCount += 1;
            else if (ch == '}')
                closeCount += 1;
        }

        currentDepth += openCount - closeCount;

        while (!activeLoops.empty() && currentDepth < activeLoops.back().bodyDepth) {
            finishedLoops.push_back(activeLoops.back());
            activeLoops.pop_back();
        }
    }

    while (!activeLoops.empty()) {
        finishedLoops.push_back(activeLoops.back());
        activeLoops.pop_back();
    }

    if (finishedLoops.empty()) {
        std::cout << "No fir.do_loop blocks found in '" << argv[1] << "'.\n";
        return 0;
    }

    std::sort(finishedLoops.begin(), finishedLoops.end(), [](const LoopInfo &a, const LoopInfo &b) {
        return a.number < b.number;
    });

    for (const auto &loop : finishedLoops) {
        printLoopResult(loop);
    }

    return 0;
}
