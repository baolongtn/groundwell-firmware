// The hub's firmware download (cloudFetch in GroundwellHub.ino) against a pretend cloud that cuts out.
// Build: cut cloud_fetch.inc out of the sketch (see .github/workflows/build.yml), then g++ -std=c++17 fetch_test.cpp
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

static int fails = 0;
#define CHECK(c) do { if (!(c)) { fails++; printf("FAIL line %d: %s\n", __LINE__, #c); } } while (0)

// ---- just enough Arduino ----
struct String : std::string {
  using std::string::string;
  String(const std::string &s) : std::string(s) {}
  String(unsigned long v) : std::string(std::to_string(v)) {}
  int indexOf(const char *s) const { size_t p = find(s); return p == npos ? -1 : (int)p; }
  String substring(int a, int b) const { return String(substr(a, b - a)); }
};
static String operator+(const String &a, const char *b) { return String(std::string(a) + b); }
static String operator+(const String &a, const String &b) { return String(std::string(a) + std::string(b)); }
static uint32_t clockMs, wdtAt, wdtMax, agains;
static uint32_t millis() { return clockMs; }
static void esp_task_wdt_reset() { if (clockMs - wdtAt > wdtMax) wdtMax = clockMs - wdtAt; wdtAt = clockMs; }
static void delay(uint32_t ms) { clockMs += ms; }
enum { M_UPDATE, S_ACT_LO };
static void evr(int, int, const char *, const char *, ...) { agains++; }
struct CpuBoost { ~CpuBoost() {} };
struct { void handleClient() {} } server;
struct { String url = "https://x.dev/api/ingest"; } cfg;
struct { char tag[40] = "h1-n1"; } cfw;
static const char *authToken() { return "Bearer x"; }
static void opProgress(uint32_t, uint32_t) {}
typedef bool (*FwSink)(const uint8_t *, size_t, void *);

// ---- the pretend cloud ----
static std::vector<uint8_t> file;
struct Plan { int code; uint32_t give; bool hang; };   // one connection: its answer, bytes before it stops, and how it stops
static std::vector<Plan> plan;                         // past the end: all is well
static size_t conns; static bool knowsFrom; static uint32_t sent, lenLie;
struct WiFiClientSecure { void setHandshakeTimeout(int) {} };
static void tlsTrust(WiFiClientSecure &) {}
struct HTTPClient {
  uint32_t pos = 0, end_ = 0, first = 0; Plan p; 
  void setTimeout(int) {} void setConnectTimeout(int) {} void setReuse(bool) {} void addHeader(const char *, const char *) {}
  bool begin(WiFiClientSecure &, const String &u) { int a = u.indexOf("&from="); first = a < 0 || !knowsFrom ? 0 : std::stoul(u.substr(a + 6)); return true; }
  int GET() {
    p = conns < plan.size() ? plan[conns] : Plan{200, UINT32_MAX, false}; conns++;
    clockMs += p.code < 0 ? 25000 : 800;
    pos = first; end_ = p.give > file.size() - first ? file.size() : first + p.give;
    return p.code;
  }
  int getSize() { return (int)(file.size() - first + lenLie); }
  HTTPClient *getStreamPtr() { return this; }
  size_t available() { return end_ - pos < 1400 ? end_ - pos : 1400; }
  int read(uint8_t *b, size_t n) { memcpy(b, &file[pos], n); pos += n; sent += n; clockMs += 20; return (int)n; }
  bool connected() { return pos < end_ || p.hang; }
  void end() {}
  static String errorToString(int) { return "connection refused"; }
};
#include "cloud_fetch.inc"

static std::vector<uint8_t> out; static size_t sinkMax;
static bool sink(const uint8_t *d, size_t n, void *) { if (out.size() + n > sinkMax) return false; out.insert(out.end(), d, d + n); return true; }
static char err[96];
static bool run(std::vector<Plan> p, bool from = true) {
  plan = p; knowsFrom = from; conns = 0; sent = 0; out.clear(); clockMs = 5000; wdtAt = clockMs; wdtMax = 0; agains = 0; err[0] = 0;
  return cloudFetch("hub", file.size(), sink, nullptr, err, sizeof err);
}

int main() {
  for (uint32_t i = 0; i < 1957000; i++) file.push_back((uint8_t)(i * 31 + (i >> 9)));
  sinkMax = file.size();
  const Plan dead{-1, 0, false}; const uint32_t HALF = 983040;

  CHECK(run({}) && out == file && conns == 1 && !agains);                                   // a good line: one connection
  CHECK(run({{200, HALF, true}}) && out == file && conns == 2 && sent == file.size());      // GW-0001, 2026-12-31: quiet at half
  CHECK(run({{200, HALF, true}}, false) && out == file && sent == file.size() + HALF);      // a cloud without "from"
  CHECK(run({{200, HALF, false}, dead, dead, {200, 1000, true}, dead}) && out == file && conns == 6 && !err[0]);
  CHECK(wdtMax < 60000);                                                                    // the hub's watchdog stays quiet
  CHECK(run({{200, 100000, true}, {502, 0, false}, {503, 0, false}}) && out == file);       // a cloud hiccup
  CHECK(!run({dead, dead, dead, dead, dead}) && conns == 5 && strstr(err, "connection refused") && wdtMax < 60000);
  CHECK(!run({{200, HALF, true}, dead, dead, dead, dead, dead}) && conns == 6 && out.size() == HALF);
  CHECK(!run({{404, 0, false}}) && conns == 1 && strstr(err, "HTTP 404"));                  // no such file: no second try
  CHECK(!run({{401, 0, false}}) && conns == 1);
  { std::vector<Plan> slow(200, Plan{200, 2000, true});                                     // a trickle: it ends in time
    CHECK(!run(slow) && clockMs - 5000 < FETCH_MAX_MS + 60000 && strstr(err, "stopped at")); }
  lenLie = 7; CHECK(!run({}) && conns == 1 && strstr(err, "the release says")); lenLie = 0;   // a wrong length is refused
  sinkMax = 5000; CHECK(!run({}) && conns == 1); sinkMax = file.size();                     // the flash refused it: no retry
  printf(fails ? "%d FAILURES\n" : "fetch: ALL PASS\n", fails);
  return fails ? 1 : 0;
}
