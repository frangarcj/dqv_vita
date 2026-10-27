/*
 * stubs.h -- imports that are deliberately NOT implemented (sockets, processes, users...).
 * Each is `<name>_stub()`: logs "UNIMPLEMENTED <name>" once (every call with -DDQV_TRACE_STUBS),
 * sets errno = ENOSYS and returns the given value (-1 / 0 / NULL). X(name, return_value).
 */
#ifndef DQV_STUBS_H
#define DQV_STUBS_H

#define STUB_LIST(X) \
    /* BSD sockets (Mono's System.Net, Unity networking: unused by the offline game) */ \
    X(accept, -1) X(bind, -1) X(connect, -1) X(listen, -1) X(socket, -1) \
    X(send, -1) X(sendto, -1) X(sendmsg, -1) X(recv, -1) X(recvfrom, -1) X(recvmsg, -1) \
    X(shutdown, -1) X(setsockopt, -1) X(getsockopt, -1) X(getsockname, -1) X(getpeername, -1) \
    X(sendfile, -1) \
    X(gethostbyname, 0) X(gethostbyaddr, 0) X(getaddrinfo, -2 /*EAI_NONAME*/) X(freeaddrinfo, 0) \
    X(inet_addr, -1) X(inet_aton, 0) X(inet_ntoa, 0) X(inet_ntop, 0) X(inet_pton, -1) \
    /* processes */ \
    X(fork, -1) X(execve, -1) X(execl, -1) X(execv, -1) X(popen, 0) X(pclose, -1) \
    X(system, -1) X(waitpid, -1) X(ptrace, -1) \
    /* users / groups / scheduling */ \
    X(getpwnam, 0) X(getpwuid, 0) X(getgrnam, 0) X(getgrgid, 0) \
    X(setresuid, 0) X(getpriority, 0) X(setpriority, 0) \
    /* NDK input/window API that FalsoNDK lacks: 0 / 0.0f / 0LL (r0:r1 both cleared) */ \
    X(AKeyEvent_getMetaState, 0) X(ALooper_wake, 0) X(AMotionEvent_getDownTime, 0) \
    X(AMotionEvent_getEdgeFlags, 0) X(AMotionEvent_getEventTime, 0) X(AMotionEvent_getFlags, 0) \
    X(AMotionEvent_getHistoricalEventTime, 0) X(AMotionEvent_getHistoricalPressure, 0) \
    X(AMotionEvent_getHistoricalSize, 0) X(AMotionEvent_getHistoricalX, 0) X(AMotionEvent_getHistoricalY, 0) \
    X(AMotionEvent_getHistorySize, 0) X(AMotionEvent_getMetaState, 0) X(AMotionEvent_getOrientation, 0) \
    X(AMotionEvent_getPressure, 0) X(AMotionEvent_getSize, 0) X(AMotionEvent_getToolMajor, 0) \
    X(AMotionEvent_getToolMinor, 0) X(AMotionEvent_getTouchMajor, 0) X(AMotionEvent_getTouchMinor, 0) \
    X(AMotionEvent_getXPrecision, 0) X(AMotionEvent_getYPrecision, 0) \
    X(ASensorEventQueue_hasEvents, 0) X(ASensorManager_destroyEventQueue, 0) X(ASensorManager_getSensorList, 0)

#ifdef __cplusplus
extern "C" {
#endif
#define STUB_DECL(name, val) long long name##_stub(void);
STUB_LIST(STUB_DECL)
#undef STUB_DECL

const char *gai_strerror_soloader(int code);
#ifdef __cplusplus
}
#endif

#endif
