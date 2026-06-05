#define _CRT_SECURE_NO_WARNINGS
#include <windows.h>
#include <ctime>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

namespace layout {
    constexpr int INNER = 89;
    constexpr int COL_A = 41, COL_B = 24, COL_C = 22;
    constexpr int P_GPU = 5, P_GI = 5, P_CI = 5, P_PID = 9, P_TYPE = 7, P_NAME = 40, P_MEM = 11;
}

struct Process {
    int gpu; std::string gi, ci; int pid; std::string type, name; int memMiB;
};

static HANDLE hOut = nullptr;

void write(const std::string& s) {
    DWORD n = 0;
    // WriteConsoleA only works on a real console; fall back to WriteFile when
    // stdout is redirected to a pipe or file.
    if (!WriteConsoleA(hOut, s.c_str(), (DWORD)s.size(), &n, nullptr))
        WriteFile(hOut, s.c_str(), (DWORD)s.size(), &n, nullptr);
}
void line(const std::string& s) { write(s + "\n"); }

std::string timestamp() {
    std::time_t t = std::time(nullptr);
    char buf[64];
    std::strftime(buf, sizeof(buf), "%a %b %d %H:%M:%S %Y", std::localtime(&t));
    return buf;
}

std::string cell(const std::string& text, int width) {
    int len = (int)text.size();
    if (len == width) return text;
    if (len <  width) return text + std::string(width - len, ' ');
    return width <= 3 ? text.substr(0, width) : "..." + text.substr(len - (width - 3));
}

std::string seg(char start, char joint, char end, char fill) {
    using namespace layout;
    return start + std::string(COL_A, fill) + joint
         + std::string(COL_B, fill) + joint + std::string(COL_C, fill) + end;
}
std::string rule() { return seg('+', '-', '+', '-'); }
std::string ribs() { return seg('+', '+', '+', '-'); }

void rowBox1(const std::string& a, const std::string& b, const std::string& c) {
    write("|" + cell(a, layout::COL_A) + "|" + cell(b, layout::COL_B)
            + "|" + cell(c, layout::COL_C) + "|\n");
}
void rowBox2(const std::string& content) {
    write("|" + cell(content, layout::INNER) + "|\n");
}

void drawGpuSummary() {
    using namespace layout;
    line(rule());
    rowBox2(" NVIDIA-SMI 576.80          Driver Version: 576.80          CUDA Version: 12.9");
    line(seg('|', '+', '+', '-'));
    rowBox1(" GPU  Name                     TCC/WDDM", " Bus-Id          Disp.A", " Volatile Uncorr. ECC");
    rowBox1(" Fan  Temp   Perf          Pwr:Usage/Cap", "           Memory-Usage", " GPU-Util  Compute M.");
    rowBox1("", "", "               MIG M.");
    line(seg('|', '+', '|', '='));
    rowBox1("   0  NVIDIA GeForce RTX 3070 ...   WDDM", "   00000000:01:00.0  On", "                  N/A");
    rowBox1(" N/A   55C    P0     26W /   N/A", "       902MiB / 8192MiB", "      4%      Default");
    rowBox1("", "", "                  N/A");
    line(ribs());
}

void drawProcesses(const std::vector<Process>& procs) {
    using namespace layout;

    write("\n");
    line(rule());
    rowBox2(" Processes:");

    auto header = [](std::string g, std::string gi, std::string ci, std::string pid,
                     std::string ty, std::string nm, std::string mem) {
        std::ostringstream h;
        h << "  " << std::left
          << std::setw(P_GPU) << g << std::setw(P_GI) << gi << std::setw(P_CI) << ci
          << std::setw(P_PID) << pid << std::setw(P_TYPE) << ty
          << "   " << std::setw(P_NAME) << nm
          << std::right << std::setw(P_MEM) << mem;
        return h.str();
    };
    rowBox2(header("GPU", "GI", "CI", "PID", "Type", "Process name", "GPU Memory"));
    rowBox2(header("", "ID", "ID", "", "", "", "Usage"));
    line("|" + std::string(INNER, '=') + "|");

    for (const auto& p : procs) {
        std::ostringstream r;
        r << "  " << std::right
          << std::setw(P_GPU) << p.gpu << std::setw(P_GI) << p.gi << std::setw(P_CI) << p.ci
          << std::setw(P_PID) << p.pid << std::setw(P_TYPE) << p.type
          << "   " << std::left << cell(p.name, P_NAME)
          << std::right << std::setw(P_MEM) << (std::to_string(p.memMiB) + "MiB");
        rowBox2(r.str());
    }
    line(rule());
}

std::string trim(const std::string& s) {
    size_t a = s.find_first_not_of(" \t\r\n");
    if (a == std::string::npos) return "";
    size_t b = s.find_last_not_of(" \t\r\n");
    return s.substr(a, b - a + 1);
}

// Parse one test-case line: "gpu,pid,type,name,mem"
// (name may itself contain commas; the last field is always the memory in MiB)
bool parseProcess(const std::string& raw, Process& out) {
    std::vector<std::string> parts;
    std::stringstream ss(raw);
    std::string field;
    while (std::getline(ss, field, ',')) parts.push_back(trim(field));
    if (parts.size() < 5) return false;

    try {
        out.gpu    = std::stoi(parts.front());
        out.pid    = std::stoi(parts[1]);
        out.type   = parts[2];
        out.memMiB = std::stoi(parts.back());
    } catch (...) {
        return false;
    }

    std::string name = parts[3];
    for (size_t i = 4; i + 1 < parts.size(); ++i) name += "," + parts[i];
    out.name = name;
    out.gi = "N/A";
    out.ci = "N/A";
    return true;
}

std::vector<Process> readTestCase() {
    std::cout << "Paste the test case (one process per line):\n"
              << "  format: gpu,pid,type,name,mem\n"
              << "  e.g.    0,1234,C+G,C:\\Windows\\System32\\dwm.exe,142\n"
              << "Finish with a blank line (or Ctrl+Z then Enter).\n\n";
    std::cout.flush();

    std::vector<Process> procs;
    std::string ln;
    while (std::getline(std::cin, ln)) {
        if (trim(ln).empty()) break;
        Process p;
        if (parseProcess(ln, p)) procs.push_back(p);
    }
    return procs;
}

int main() {
    hOut = GetStdHandle(STD_OUTPUT_HANDLE);

    std::vector<Process> procs = readTestCase();

    write("\n");
    line(timestamp());
    drawGpuSummary();
    drawProcesses(procs);
    return 0;
}
