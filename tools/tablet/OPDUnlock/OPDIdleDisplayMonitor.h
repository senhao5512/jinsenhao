// SPDX-License-Identifier: BSD-2-Clause-Patent
#pragma once
#include <stdint.h>
#include <string>
#include <sys/types.h>

void startIdleDisplayMonitor();
bool idleDisplayPeerAllowed(uid_t uid, pid_t pid, uint32_t audit, const std::string &path);
int idleDisplayMode(bool &available);
const char *setIdleDisplayMode(int mode); // nullptr on success, otherwise an IPC error code

std::string claimIdleLock(uid_t uid, pid_t pid, uint32_t audit, const std::string &path);
void notifyKernelLockState(int32_t locked, bool force = false);
