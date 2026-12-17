#include <cstdint>
#include <iostream>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

#include "vietinput/config_file.hpp"
#include "vietinput/engine.hpp"
#include "vietinput/utf.hpp"

namespace {

using vietinput::utf32ToUtf8;
using vietinput::utf8ToUtf32;

struct ScreenSimulator {
  vietinput::Engine engine;
  std::u32string screen;

  explicit ScreenSimulator(vietinput::EngineConfig cfg = {}) : engine(cfg) {}

  vietinput::EngineUpdate insertChar(char32_t ch) {
    auto upd = engine.insert(ch);
    if (upd.action.passthrough) {
      screen.push_back(ch);
    } else {
      applyDiff(upd.action);
    }
    return upd;
  }

  vietinput::EngineUpdate pressBackspace() {
    auto upd = engine.backspace();
    if (upd.action.passthrough) {
      if (!screen.empty()) {
        screen.pop_back();
      }
    } else {
      applyDiff(upd.action);
    }
    return upd;
  }

  void applyDiff(const vietinput::EditAction &action) {
    for (std::size_t i = 0; i < action.deleteBack && !screen.empty(); ++i) {
      screen.pop_back();
    }
    screen += action.insertText;
  }

  vietinput::EngineUpdate processToken(const std::string &token) {
    if (token == "<SPACE>") {
      return insertChar(U' ');
    }
    if (token == "<BS>") {
      return pressBackspace();
    }
    if (token == "<ENTER>") {
      return insertChar(U'\n');
    }
    if (token == "<LEFT>" || token == "<RIGHT>" || token == "<CLICK>") {
      engine.invalidateHistory();
      return {};
    }
    if (token == "<RESET>") {
      screen.clear();
      return engine.reset();
    }

    vietinput::EngineUpdate last;
    for (char32_t ch : utf8ToUtf32(token)) {
      last = insertChar(ch);
    }
    return last;
  }
};

void printUsage() {
  std::cout
      << "OSVNKey CLI Simulator\n"
      << "Usage:\n"
      << "  viet_cli [--config <path>] [--vni] [--telex] --eval \"<token "
         "sequence>\"\n"
      << "  viet_cli [--config <path>] [--vni] [--telex]\n\n"
      << "Special tokens: <SPACE> <BS> <ENTER> <LEFT> <RIGHT> <CLICK> <RESET>\n"
      << "REPL commands:  /telex /vni /reset /quit\n";
}

void printState(const ScreenSimulator &sim,
                const vietinput::EngineUpdate &upd) {
  std::cout << "[screen]  \"" << utf32ToUtf8(sim.screen) << "\"\n"
            << "[preedit] \"" << utf32ToUtf8(sim.engine.preedit()) << "\""
            << "  [history] " << sim.engine.historySize()
            << "  [action] del=" << upd.action.deleteBack << " ins=\""
            << utf32ToUtf8(upd.action.insertText) << "\""
            << " pass=" << (upd.action.passthrough ? "true" : "false")
            << (upd.restoredFromHistory ? " (restored)" : "") << "\n";
}

} // namespace

int main(int argc, char **argv) {
  vietinput::EngineConfig config;
  std::string configPath;
  bool overrideMethod = false;
  vietinput::InputMethod methodOverride = vietinput::InputMethod::Telex;
  std::vector<std::string> evalSequences;

  for (int i = 1; i < argc; ++i) {
    const std::string arg = argv[i];
    if (arg == "--config") {
      if (i + 1 >= argc) {
        std::cerr << "--config requires a file path\n";
        return 1;
      }
      configPath = argv[++i];
    } else if (arg == "--vni") {
      overrideMethod = true;
      methodOverride = vietinput::InputMethod::Vni;
    } else if (arg == "--telex") {
      overrideMethod = true;
      methodOverride = vietinput::InputMethod::Telex;
    } else if (arg == "--eval") {
      if (i + 1 >= argc) {
        std::cerr << "--eval requires an argument\n";
        return 1;
      }
      evalSequences.emplace_back(argv[++i]);
    } else if (arg == "--help" || arg == "-h") {
      printUsage();
      return 0;
    } else {
      std::cerr << "Unknown option: " << arg << "\n";
      printUsage();
      return 1;
    }
  }

  if (!configPath.empty()) {
    auto loaded = vietinput::loadConfigFile(configPath, false);
    if (!loaded.fileFound) {
      std::cerr << "Warning: config file not found: " << configPath << "\n";
    }
    for (const auto &warn : loaded.warnings) {
      std::cerr << "Config warning: " << warn << "\n";
    }
    config = loaded.settings.engine;
  }
  if (overrideMethod) {
    config.inputMethod = methodOverride;
  }

  ScreenSimulator sim(config);

if (!evalSequences.empty()) {
  for (const auto &seq : evalSequences) {
    std::istringstream iss(seq);
    std::string tok;
    while (iss >> tok) {
      sim.processToken(tok);
    }
  }
  std::cout << utf32ToUtf8(sim.screen) << "\n";
  return 0;
}

std::cout << "OSVNKey Simulator (type tokens or commands; /quit to exit)\n";
std::cout << "Tokens: <SPACE> <BS> <ENTER> <LEFT> <RIGHT> <CLICK> <RESET>\n";
std::string line;
while (true) {
  std::cout << "> " << std::flush;
  if (!std::getline(std::cin, line)) {
    break;
  }
  if (line == "/quit") {
    break;
  }
  if (line == "/telex") {
    auto cfg = sim.engine.config();
    cfg.inputMethod = vietinput::InputMethod::Telex;
    sim.engine.setConfig(cfg);
    std::cout << "Switched to Telex\n";
    continue;
  }
  if (line == "/vni") {
    auto cfg = sim.engine.config();
    cfg.inputMethod = vietinput::InputMethod::Vni;
    sim.engine.setConfig(cfg);
    std::cout << "Switched to VNI\n";
    continue;
  }
  if (line == "/reset") {
    sim.screen.clear();
    auto upd = sim.engine.reset();
    printState(sim, upd);
    continue;
  }

  std::istringstream iss(line);
  std::string tok;
  vietinput::EngineUpdate last;
  bool processedAny = false;
  while (iss >> tok) {
    last = sim.processToken(tok);
    processedAny = true;
  }
  if (processedAny) {
    printState(sim, last);
  }
}

return 0;
}
