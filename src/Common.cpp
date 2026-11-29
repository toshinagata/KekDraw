
#include "Common.h"
#include <stdio.h>
#include <wx/stdpaths.h>
#include <wx/filename.h>

std::string string_format(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    int size = vsnprintf(nullptr, 0, fmt, ap);
    va_end(ap);
    std::string str(size, '\0');
    va_start(ap, fmt);
    int n = vsnprintf((char *)str.data(), size + 1, fmt, ap);
    va_end(ap);
    return str;
}

int dprintf(const char *fmt, ...)
{
    static FILE *fp = nullptr;
    if (fp == nullptr) {
        //  Set the log file for debug
        wxFileName fn(wxStandardPaths::Get().GetExecutablePath());
        #ifdef __WXMAC__
        fn.RemoveLastDir(); // Moves up to: .../AppName.app/Contents/
        fn.RemoveLastDir(); // Moves up to: .../AppName.app/
        fn.RemoveLastDir(); // Moves up to the parent: .../dir/
        #endif
        wxString dir = fn.GetPath();
        wxString logname = dir + "/_KekDraw.debug.log";
        fp = wxFopen(logname, "w");
        if (fp == nullptr) {
            logname = wxStandardPaths::Get().GetDocumentsDir() + "/_KekDraw.debug.log";
            fp = wxFopen(logname, "w");
        }
    }
    va_list ap;
    va_start(ap, fmt);
    int n = vprintf(fmt, ap);
    va_end(ap);
    if (fp) {
        va_start(ap, fmt);
        n = vfprintf(fp, fmt, ap);
        va_end(ap);
        fflush(fp);
    }
    return n;
}
