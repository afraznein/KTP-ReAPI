// Host-side test of the hookchain dispatch loops in reapi/src/hook_callback.h.
// Build: g++ -std=c++14 -I reapi/src tests/hookchain_clear_test.cpp -o hookchain_clear_test
// A map change run from inside a handler frees and refills the handler lists;
// the loops must stop instead of walking into the next map's handlers.

#include <algorithm>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <functional>
#include <map>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

typedef uint8_t uint8;
typedef int8_t int8;
typedef int16_t int16;
typedef int32_t int32;
typedef unsigned long ULONG;

struct CBaseEntity;
struct edict_t;
struct entvars_t;
struct TraceResult;
struct tagAMX;
typedef tagAMX AMX;
struct Vector { float x, y, z; };
typedef void (*ENTITYINIT)(entvars_t *);

#define likely(x) __builtin_expect(!!(x), 1)
#define unlikely(x) __builtin_expect(!!(x), 0)
#define NOINLINE
#define DLLEXPORT
#define AMX_ERR_ASSERT 7

template <typename A, typename B>
static auto min(A a, B b) -> decltype(a + b) { return a < b ? a : b; }

class CTempStrings
{
public:
	char *push(AMX *) { return nullptr; }
	void pop(size_t) {}
};

enum fwdstate { FSTATE_INVALID = 0, FSTATE_ENABLED, FSTATE_PAUSED, FSTATE_STOPPED };

// Every handler object ever created, and whether it is still alive. A cleared
// handler is marked freed but kept in memory, so touching one is counted rather
// than being undefined behaviour in the test itself.
static std::vector<bool> g_alive;
static int g_deadCalls = 0;
static int g_errorCalls = 0;

class CAmxxHookBase
{
public:
	explicit CAmxxHookBase(int fwd) : m_fwd(fwd), m_id((int)g_alive.size()) { g_alive.push_back(true); }
	void Free() { g_alive[m_id] = false; }
	int GetFwdIndex() const { check(); return m_fwd; }
	int GetIndex() const { check(); return m_fwd; }
	fwdstate GetState() const { check(); return FSTATE_ENABLED; }
	void Error(int, const char *, ...) { check(); g_errorCalls++; }

private:
	void check() const { if (!g_alive[m_id]) g_deadCalls++; }
	int m_fwd, m_id;
};

struct hook_t
{
	std::vector<CAmxxHookBase *> pre;
	std::vector<CAmxxHookBase *> post;
	bool wasCalled;

	void clear()
	{
		for (auto h : pre) h->Free();
		for (auto h : post) h->Free();
		pre.clear();
		post.clear();
	}
};

static hook_t g_hook;
unsigned int g_hookClearGeneration = 0;

struct
{
	hook_t *getHookFast(size_t) const { return &g_hook; }
} g_hookManager;

// Forward index -> handler body. Each body returns an HC_* value.
static std::map<int, std::function<int(int)>> g_handlers;
static std::vector<int> g_calls;

static int ExecuteForwardStub(int fwd, ...)
{
	va_list ap;
	va_start(ap, fwd);
	int arg = va_arg(ap, int);
	va_end(ap);
	g_calls.push_back(fwd);
	auto it = g_handlers.find(fwd);
	return it == g_handlers.end() ? 0 : it->second(arg);
}

struct
{
	int (*ExecuteForward)(int, ...);
} g_amxxapi = { ExecuteForwardStub };

#define REAPI_HOOKCHAIN_DISPATCH_ONLY
#include "hook_callback.h"

hookctx_t *g_hookCtx = nullptr;
CTempStrings hookctx_t::s_temp_strings;

// What a map change does to the lists: CHookManager::Clear, then the next map's
// plugins register again.
static void MapChange(std::vector<int> newPre, std::vector<int> newPost)
{
	g_hookClearGeneration++;
	g_hook.clear();
	for (int f : newPre) g_hook.pre.push_back(new CAmxxHookBase(f));
	for (int f : newPost) g_hook.post.push_back(new CAmxxHookBase(f));
}

static void Setup(std::vector<int> pre, std::vector<int> post)
{
	g_hook.clear();
	g_handlers.clear();
	g_calls.clear();
	g_deadCalls = 0;
	g_errorCalls = 0;
	for (int f : pre) g_hook.pre.push_back(new CAmxxHookBase(f));
	for (int f : post) g_hook.post.push_back(new CAmxxHookBase(f));
}

static int g_failures = 0;

static void Expect(bool ok, const char *name, const std::vector<int> &calls)
{
	std::string got;
	for (int c : calls) got += std::to_string(c) + " ";
	std::printf("%s %s (calls: %s)\n", ok ? "PASS" : "FAIL", name, got.c_str());
	if (!ok) g_failures++;
}

static int g_originalCalls = 0;
static void VoidOriginal(int) { g_originalCalls++; }
static int IntOriginal(int a) { g_originalCalls++; return a; }

int main()
{
	// Control: no map change, every handler runs once in order.
	Setup({1, 2}, {3, 4});
	g_originalCalls = 0;
	callVoidForward(0, VoidOriginal, 5);
	Expect(g_calls == std::vector<int>({1, 2, 3, 4}) && g_originalCalls == 1 && !g_deadCalls,
		"void: no map change runs pre, original and post", g_calls);

	// A pre handler changes the map; the next map registers the same count.
	Setup({1, 2}, {3});
	g_handlers[1] = [](int) { MapChange({11, 12}, {13}); return 0; };
	callVoidForward(0, VoidOriginal, 5);
	Expect(g_calls == std::vector<int>({1}) && !g_deadCalls,
		"void: pre handler map change stops the pre loop and skips post", g_calls);

	// The old map's call must not run on the map that replaced it.
	Setup({1}, {});
	g_handlers[1] = [](int) { MapChange({11}, {}); return 0; };
	g_originalCalls = 0;
	callVoidForward(0, VoidOriginal, 5);
	Expect(g_calls == std::vector<int>({1}) && g_originalCalls == 0,
		"void: pre handler map change skips original", g_calls);

	// The next map registers fewer handlers: the old loop would read freed ones.
	Setup({1, 2, 3}, {});
	g_handlers[1] = [](int) { MapChange({11}, {}); return 0; };
	callVoidForward(0, VoidOriginal, 5);
	Expect(g_calls == std::vector<int>({1}) && !g_deadCalls,
		"void: pre handler map change to a shorter list touches no freed handler", g_calls);

	// A post handler changes the map.
	Setup({}, {3, 4});
	g_handlers[3] = [](int) { MapChange({}, {13, 14}); return 0; };
	callVoidForward(0, VoidOriginal, 5);
	Expect(g_calls == std::vector<int>({3}) && !g_deadCalls,
		"void: post handler map change stops the post loop", g_calls);

	// The handler's own return still counts: HC_SUPERCEDE skips original.
	Setup({1, 2}, {});
	g_handlers[1] = [](int) { MapChange({11, 12}, {}); return (int)HC_SUPERCEDE; };
	g_originalCalls = 0;
	callVoidForward(0, VoidOriginal, 5);
	Expect(g_calls == std::vector<int>({1}) && g_originalCalls == 0,
		"void: the changing handler's HC_SUPERCEDE is still honoured", g_calls);

	// Non-void control.
	Setup({1, 2}, {3, 4});
	g_originalCalls = 0;
	int r = callForward<int>(0, IntOriginal, 5);
	Expect(g_calls == std::vector<int>({1, 2, 3, 4}) && r == 5 && g_originalCalls == 1,
		"int: no map change runs pre, original and post", g_calls);

	Setup({1, 2}, {3});
	g_handlers[1] = [](int) { MapChange({11, 12}, {13}); return 0; };
	callForward<int>(0, IntOriginal, 5);
	Expect(g_calls == std::vector<int>({1}) && !g_deadCalls,
		"int: pre handler map change stops the pre loop and skips post", g_calls);

	// Original is skipped once a handler has set the return value.
	Setup({1}, {});
	g_handlers[1] = [](int) { g_hookCtx->retVal._integer = 9; g_hookCtx->retVal.set = true; MapChange({11}, {}); return 0; };
	g_originalCalls = 0;
	r = callForward<int>(0, IntOriginal, 5);
	Expect(g_calls == std::vector<int>({1}) && r == 9 && g_originalCalls == 0,
		"int: pre handler map change with a return value skips original", g_calls);

	// Without one the caller still needs a value, so original runs.
	Setup({1}, {});
	g_handlers[1] = [](int) { MapChange({11}, {}); return 0; };
	g_originalCalls = 0;
	r = callForward<int>(0, IntOriginal, 5);
	Expect(g_calls == std::vector<int>({1}) && r == 5 && g_originalCalls == 1,
		"int: pre handler map change without a return value runs original", g_calls);

	// Control: a return value alone, with no map change, still runs original.
	Setup({1}, {});
	g_handlers[1] = [](int) { g_hookCtx->retVal._integer = 9; g_hookCtx->retVal.set = true; return 0; };
	g_originalCalls = 0;
	r = callForward<int>(0, IntOriginal, 5);
	Expect(r == 9 && g_originalCalls == 1,
		"int: a return value without a map change still runs original", g_calls);

	// HC_SUPERCEDE without a return value set reports through fwd->Error, which is freed.
	Setup({1, 2}, {});
	g_handlers[1] = [](int) { MapChange({11}, {}); return (int)HC_SUPERCEDE; };
	callForward<int>(0, IntOriginal, 5);
	Expect(g_calls == std::vector<int>({1}) && !g_deadCalls && !g_errorCalls,
		"int: no error is raised on a freed handler", g_calls);

	Setup({}, {3, 4});
	g_handlers[3] = [](int) { MapChange({}, {13, 14}); return 0; };
	callForward<int>(0, IntOriginal, 5);
	Expect(g_calls == std::vector<int>({3}) && !g_deadCalls,
		"int: post handler map change stops the post loop", g_calls);

	// The existing guard: a map change inside original skips the post loop.
	Setup({1}, {3});
	g_originalCalls = 0;
	callVoidForward(0, [](int) { g_originalCalls++; MapChange({11}, {13}); }, 5);
	Expect(g_calls == std::vector<int>({1}) && g_originalCalls == 1,
		"void: map change inside original skips post", g_calls);

	std::printf("%s: %d failure(s)\n", g_failures ? "FAILED" : "OK", g_failures);
	return g_failures ? 1 : 0;
}
