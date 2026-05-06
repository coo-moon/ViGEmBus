/*
 * Kernel-mode CRT stubs for missing UCRT __stdio_common_* functions.
 * The DMF library uses sprintf_s which generates calls to these UCRT
 * internal functions. These aren't available in kernel mode via libcntpr.lib.
 */
#include <ntddk.h>
#include <ntstrsafe.h>
#include <stdarg.h>

/* _locale_t should be available from UCRT headers included via ntddk.h chain */

/* Minimal implementation of vsnprintf for kernel mode */
static int kern_vsnprintf(char *buf, size_t size, const char *fmt, va_list args)
{
    NTSTATUS status;
    size_t len;

    if (size == 0) return 0;

    /* Use RtlStringCbVPrintfA for kernel-mode safe formatting */
    status = RtlStringCbVPrintfA(buf, size, fmt, args);
    if (status == STATUS_SUCCESS) {
        status = RtlStringCbLengthA(buf, size, &len);
        if (NT_SUCCESS(status)) return (int)len;
    }
    return 0;
}

int __cdecl __stdio_common_vsprintf(
    unsigned __int64 const options,
    char *const buffer,
    size_t const buffer_count,
    char const *const format,
    _locale_t const locale,
    va_list const args)
{
    (void)options;
    (void)locale;
    return kern_vsnprintf(buffer, buffer_count, format, args);
}

int __cdecl __stdio_common_vsprintf_s(
    unsigned __int64 const options,
    char *const buffer,
    size_t const buffer_count,
    char const *const format,
    _locale_t const locale,
    va_list const args)
{
    (void)options;
    (void)locale;
    return kern_vsnprintf(buffer, buffer_count, format, args);
}

int __cdecl __stdio_common_vswprintf(
    unsigned __int64 const options,
    wchar_t *const buffer,
    size_t const buffer_count,
    wchar_t const *const format,
    _locale_t const locale,
    va_list const args)
{
    NTSTATUS status;
    size_t len;

    (void)options;
    (void)locale;

    if (buffer_count == 0) return 0;

    status = RtlStringCbVPrintfW(buffer, buffer_count * sizeof(wchar_t), format, args);
    if (status == STATUS_SUCCESS) {
        status = RtlStringCbLengthW(buffer, buffer_count * sizeof(wchar_t), &len);
        if (NT_SUCCESS(status)) return (int)len;
    }
    return 0;
}
