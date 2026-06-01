#include <algorithm>
#include <cstring>
#include <fstream>
#include <iostream>
#include <set>
#include <sstream>
#include <string>
#include <vector>
#include <unordered_map>
#include <functional>
#include <cctype>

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
    struct WriteRecord {
        std::string base;
        std::string index;
        std::set<std::string> deps;
        std::string raw;
    };
    std::vector<WriteRecord> writes;
    std::vector<WriteRecord> reads;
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
        } else {
            // Handle FIR text that uses the "to" keyword, e.g.:
            //   fir.store %val to %ptr : !fir.ref<f32>
            std::string lowered = operandText;
            // find 'to' token
            size_t toPos = lowered.find(" to ");
            if (toPos == std::string::npos)
                toPos = lowered.find("\tto ");
            if (toPos == std::string::npos)
                toPos = lowered.find(" to\t");
            if (toPos != std::string::npos) {
                std::string afterTo = operandText.substr(toPos + 4);
                // remove any trailing ':' or types
                size_t colon = afterTo.find(':');
                if (colon != std::string::npos)
                    afterTo = afterTo.substr(0, colon);
                std::string tgt = trim(afterTo);
                if (!tgt.empty())
                    targets.push_back(tgt);
            } else {
                // as a fallback, try to split by whitespace and take last token
                std::istringstream iss(operandText);
                std::string token, last;
                while (iss >> token) last = token;
                if (!last.empty())
                    targets.push_back(last);
            }
        }

        searchPos = storePos + (sizeof("fir.store") - 1);
    }

    return targets;
}

static std::vector<std::string> extractLoadTargets(const std::string &line) {
    std::vector<std::string> targets;
    size_t searchPos = 0;
    while (true) {
        size_t loadPos = line.find("fir.load", searchPos);
        if (loadPos == std::string::npos) break;

        size_t colonPos = line.find(':', loadPos);
        std::string operandText;
        if (colonPos != std::string::npos) {
            operandText = line.substr(loadPos + (sizeof("fir.load") - 1), colonPos - (loadPos + (sizeof("fir.load") - 1)));
        } else {
            operandText = line.substr(loadPos + (sizeof("fir.load") - 1));
        }

        // load has a single operand
        std::istringstream iss(operandText);
        std::string token;
        if (iss >> token) {
            targets.push_back(trim(token));
        }

        searchPos = loadPos + (sizeof("fir.load") - 1);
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

    // Read entire file into memory for cross-referencing SSA defs
    std::vector<std::string> allLines;
    input.clear();
    input.seekg(0);
    while (std::getline(input, line)) {
        allLines.push_back(line);
    }

    // Build SSA dependency map and array_coor map
    std::unordered_map<std::string, std::set<std::string>> ssaDeps;
    std::unordered_map<std::string, std::pair<std::string, std::string>> arrayCoors; // lhs -> (base, index)

    auto extractPercentTokens = [&](const std::string &text) {
        std::set<std::string> tokens;
        for (size_t i = 0; i < text.size(); ++i) {
            if (text[i] == '%') {
                size_t j = i + 1;
                while (j < text.size() && (isalnum((unsigned char)text[j]) || text[j] == '_' )) j++;
                tokens.insert(text.substr(i, j - i));
                i = j;
            }
        }
        return tokens;
    };

    for (const auto &l : allLines) {
        std::string trimmed = trim(l);
        if (trimmed.empty()) continue;
        // SSA def: starts with %<id> =
        if (trimmed.size() > 1 && trimmed[0] == '%') {
            // get lhs token
            std::istringstream iss(trimmed);
            std::string lhs;
            iss >> lhs; // lhs is like %28
            size_t eq = trimmed.find('=');
            if (eq != std::string::npos) {
                std::string rhs = trimmed.substr(eq + 1);
                auto deps = extractPercentTokens(rhs);
                if (!deps.empty()) ssaDeps[lhs] = deps;

                // detect array_coor definitions
                size_t pos = trimmed.find("= fir.array_coor");
                if (pos != std::string::npos) {
                    // find base token: first '%' after 'fir.array_coor'
                    size_t basePos = trimmed.find('%', pos);
                    std::string base;
                    if (basePos != std::string::npos) {
                        size_t j = basePos + 1;
                        while (j < trimmed.size() && (isalnum((unsigned char)trimmed[j]) || trimmed[j] == '_' )) j++;
                        base = trimmed.substr(basePos, j - basePos);
                    }

                    // find index token: last '%' before ':'
                    size_t colon = trimmed.find(':');
                    size_t idxPos = std::string::npos;
                    if (colon != std::string::npos) idxPos = trimmed.rfind('%', colon);
                    if (idxPos == std::string::npos) idxPos = trimmed.rfind('%');
                    std::string idx;
                    if (idxPos != std::string::npos) {
                        size_t j = idxPos + 1;
                        while (j < trimmed.size() && (isalnum((unsigned char)trimmed[j]) || trimmed[j] == '_' )) j++;
                        idx = trimmed.substr(idxPos, j - idxPos);
                    }

                    if (!lhs.empty() && !base.empty()) {
                        arrayCoors[lhs] = std::make_pair(base, idx);
                    }
                }
            }
        }
    }

    // helper to gather deps recursively (limited depth)
    std::function<std::set<std::string>(const std::string&, int)> gatherDeps;
    gatherDeps = [&](const std::string &tok, int depth) -> std::set<std::string> {
        std::set<std::string> out;
        if (depth <= 0) return out;
        if (ssaDeps.count(tok)) {
            for (auto &d : ssaDeps[tok]) {
                out.insert(d);
                auto sub = gatherDeps(d, depth - 1);
                out.insert(sub.begin(), sub.end());
            }
        }
        return out;
    };

    // Rewind input for main loop processing
    input.clear();
    input.seekg(0);
    
    // reset line variable for processing
    line.clear();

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
                std::string t = trim(target);
                for (auto &loop : activeLoops) {
                    loop.storeCount += 1;

                    // Resolve array_coor temporaries to (base, index)
                    std::string base = t;
                    std::string indexTok;
                    std::set<std::string> deps;

                    // If t is an SSA temporary defined via array_coor, map it
                    if (arrayCoors.count(t)) {
                        base = arrayCoors[t].first;
                        indexTok = arrayCoors[t].second;
                        if (!indexTok.empty()) {
                            deps = gatherDeps(indexTok, 4);
                            deps.insert(indexTok);
                        }
                    } else {
                        // If target itself is an array_coor textual occurrence like '%array(%idx)'
                        // try to extract a base token starting with '%'
                        size_t pos = t.find('%');
                        if (pos != std::string::npos) {
                            // crude base extraction
                            size_t j = pos + 1;
                            while (j < t.size() && (isalnum((unsigned char)t[j]) || t[j] == '_' )) j++;
                            base = t.substr(pos, j - pos);
                        }
                    }

                    // duplicate same exact base+index
                    bool duplicate = false;
                    for (auto &w : loop.writes) {
                        if (w.base == base && w.index == indexTok) {
                            duplicate = true;
                            break;
                        }
                    }
                    if (duplicate) {
                        loop.repeatedWriteDetected = true;
                    }

                    // add write record
                    LoopInfo::WriteRecord wr;
                    wr.base = base;
                    wr.index = indexTok;
                    wr.deps = deps;
                    wr.raw = t;
                    loop.writes.push_back(wr);

                    // store textual set for backward compatibility
                    loop.writeTargets.insert(t);
                }
            }
                // Also extract load targets on this line and record reads
                auto loadTargets = extractLoadTargets(trimmedLine);
                for (auto &lt : loadTargets) {
                    std::string t = trim(lt);
                    for (auto &loop : activeLoops) {
                        std::string base = t;
                        std::string indexTok;
                        std::set<std::string> deps;
                        if (arrayCoors.count(t)) {
                            base = arrayCoors[t].first;
                            indexTok = arrayCoors[t].second;
                            if (!indexTok.empty()) {
                                deps = gatherDeps(indexTok, 4);
                                deps.insert(indexTok);
                            }
                        }
                        LoopInfo::WriteRecord wr;
                        wr.base = base;
                        wr.index = indexTok;
                        wr.deps = deps;
                        wr.raw = t;
                        loop.reads.push_back(wr);
                    }
                }

                // After adding writes and reads for this line, perform dependency checks per active loop
                for (auto &loop : activeLoops) {
                    // If any two writes target same base and have intersecting dep sets, mark Not Safe
                    for (size_t i = 0; i < loop.writes.size(); ++i) {
                        for (size_t j = i + 1; j < loop.writes.size(); ++j) {
                            auto &a = loop.writes[i];
                            auto &b = loop.writes[j];
                            if (a.base == b.base) {
                                if (!a.index.empty() && !b.index.empty() && a.index == b.index) {
                                    loop.repeatedWriteDetected = true;
                                    continue;
                                }
                                std::set<std::string> inter;
                                for (auto &x : a.deps) if (b.deps.count(x)) inter.insert(x);
                                if (!inter.empty()) {
                                    loop.repeatedWriteDetected = true;
                                }
                            }
                        }
                    }

                    // If any write and any read target same base and their dep sets intersect, mark Not Safe
                    for (auto &w : loop.writes) {
                        for (auto &r : loop.reads) {
                            if (w.base == r.base) {
                                std::set<std::string> inter;
                                for (auto &x : w.deps) if (r.deps.count(x)) inter.insert(x);
                                if (!inter.empty()) {
                                    loop.repeatedWriteDetected = true;
                                }
                            }
                        }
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
