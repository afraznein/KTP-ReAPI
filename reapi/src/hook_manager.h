#pragma once

#include "amx_hook.h"
#include "hook_list.h"

class CHookManager
{
public:
	void Clear() const;
	cell addHandler(AMX *amx, int func, const char *funcname, int forward, bool post) const;
	hook_t *getHook(size_t func) const;
	CAmxxHookBase *getAmxxHook(cell hook) const;

	hook_t *getHookFast(size_t func) const {
		return m_hooklist[func];
	}

private:
	hooklist_t m_hooklist;
};

extern CHookManager g_hookManager;

// Bumped on every hook-list clear, so a hookchain call can tell its handlers
// were torn down and re-registered while its original was running.
extern unsigned int g_hookClearGeneration;
