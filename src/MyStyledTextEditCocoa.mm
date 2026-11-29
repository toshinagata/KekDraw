#import <Cocoa/Cocoa.h>
#import <objc/runtime.h>

#include "MyStyledTextEdit.h"

#include <algorithm>
#include <cstdio>
#include <unordered_map>
#include <vector>
#include <wx/log.h>

@interface KekDrawIMEState : NSObject {
@public
    MyStyledTextEdit* textEdit;
    NSString* markedText;
    NSRange markedSelection;
}
@end

@implementation KekDrawIMEState
- (void)dealloc
{
    [markedText release];
    [super dealloc];
}
@end

namespace {

char s_imeStateKey;

using OriginalMethods = std::unordered_map<SEL, IMP>;
std::unordered_map<Class, OriginalMethods>& OriginalImplementations()
{
    static std::unordered_map<Class, OriginalMethods> implementations;
    return implementations;
}

KekDrawIMEState* StateForView(id view)
{
    return (KekDrawIMEState*)objc_getAssociatedObject(view, &s_imeStateKey);
}

IMP OriginalForView(id view, SEL selector)
{
    for (Class viewClass = object_getClass(view); viewClass; viewClass = class_getSuperclass(viewClass)) {
        auto classIt = OriginalImplementations().find(viewClass);
        if (classIt == OriginalImplementations().end())
            continue;
        auto methodIt = classIt->second.find(selector);
        if (methodIt != classIt->second.end())
            return methodIt->second;
    }
    return nullptr;
}

NSString* StringFromWide(const std::wstring& text)
{
    wxScopedCharBuffer utf8 = wxString(text).utf8_str();
    return utf8.data() ? [NSString stringWithUTF8String:utf8.data()] : @"";
}

std::wstring WideStringFromNSString(NSString* text)
{
    return wxString([text UTF8String], wxConvUTF8).ToStdWstring();
}

NSUInteger DocumentLocation(KekDrawIMEState* state)
{
    if (!state || !state->textEdit)
        return 0;
    auto selection = state->textEdit->GetSelection();
    std::wstring content = state->textEdit->GetValue();
    size_t position = std::min(selection.first, content.length());
    return [StringFromWide(content.substr(0, position)) length];
}

void UpdateControlComposition(KekDrawIMEState* state)
{
    if (!state || !state->textEdit)
        return;
    NSString* markedText = state->markedText ?: @"";
    NSUInteger cursorPos = std::min(state->markedSelection.location, [markedText length]);
    state->textEdit->SetCompositionText(
        WideStringFromNSString(markedText),
        WideStringFromNSString([markedText substringToIndex:cursorPos]).length());
}

void SetMarkedText(id self, SEL selector, id text, NSRange selectedRange, NSRange replacementRange)
{
    wxUnusedVar(selector);
    wxUnusedVar(replacementRange);
    KekDrawIMEState* state = StateForView(self);
    if (!state)
        return;
    NSString* string = [text isKindOfClass:[NSAttributedString class]] ? [text string] : text;
    [state->markedText release];
    state->markedText = [string copy];
    NSUInteger markedLength = [state->markedText length];
    NSUInteger selectionLocation = selectedRange.location == NSNotFound
        ? markedLength : std::min(selectedRange.location, markedLength);
    NSUInteger selectionLength = std::min(selectedRange.length, markedLength - selectionLocation);
    selectedRange = NSMakeRange(selectionLocation, selectionLength);
    state->markedSelection = selectedRange;
    UpdateControlComposition(state);
    [self setNeedsDisplay:YES];
}

void UnmarkText(id self, SEL selector)
{
    KekDrawIMEState* state = StateForView(self);
    if (state) {
        [state->markedText release];
        state->markedText = nil;
        state->markedSelection = NSMakeRange(0, 0);
        UpdateControlComposition(state);
        [self setNeedsDisplay:YES];
    }

    if (IMP original = OriginalForView(self, selector))
        reinterpret_cast<void (*)(id, SEL)>(original)(self, selector);
}

BOOL HasMarkedText(id self, SEL selector)
{
    KekDrawIMEState* state = StateForView(self);
    if (state)
        return [state->markedText length] > 0;
    if (IMP original = OriginalForView(self, selector))
        return reinterpret_cast<BOOL (*)(id, SEL)>(original)(self, selector);
    return NO;
}

NSRange MarkedRange(id self, SEL selector)
{
    KekDrawIMEState* state = StateForView(self);
    if (state && [state->markedText length] > 0)
        return NSMakeRange(DocumentLocation(state), [state->markedText length]);
    if (IMP original = OriginalForView(self, selector))
        return reinterpret_cast<NSRange (*)(id, SEL)>(original)(self, selector);
    return NSMakeRange(NSNotFound, 0);
}

NSRange SelectedRange(id self, SEL selector)
{
    KekDrawIMEState* state = StateForView(self);
    if (state && [state->markedText length] > 0) {
        return NSMakeRange(DocumentLocation(state) + state->markedSelection.location,
                           state->markedSelection.length);
    }
    if (IMP original = OriginalForView(self, selector))
        return reinterpret_cast<NSRange (*)(id, SEL)>(original)(self, selector);
    return NSMakeRange(NSNotFound, 0);
}

NSAttributedString* AttributedSubstring(id self, SEL selector, NSRange range,
                                        NSRangePointer actualRange)
{
    KekDrawIMEState* state = StateForView(self);
    if (state && [state->markedText length] > 0) {
        NSUInteger start = DocumentLocation(state);
        NSRange marked = NSMakeRange(start, [state->markedText length]);
        NSRange intersection = NSIntersectionRange(range, marked);
        if (intersection.location != NSNotFound && intersection.length > 0) {
            if (actualRange)
                *actualRange = intersection;
            NSRange localRange = NSMakeRange(intersection.location - start, intersection.length);
            return [[[NSAttributedString alloc]
                initWithString:[state->markedText substringWithRange:localRange]] autorelease];
        }
    }
    if (IMP original = OriginalForView(self, selector)) {
        return reinterpret_cast<NSAttributedString* (*)(id, SEL, NSRange, NSRangePointer)>(
            original)(self, selector, range, actualRange);
    }
    return nil;
}

NSRect FirstRectForCharacterRange(id self, SEL selector, NSRange range, NSRangePointer actualRange)
{
    wxUnusedVar(selector);
    wxUnusedVar(range);
    KekDrawIMEState* state = StateForView(self);
    NSWindow* window = [self window];
    if (state && state->textEdit && window) {
        wxRect caret = state->textEdit->GetCompositionCaretRect();
        NSRect localRect = NSMakeRect(caret.x, caret.y, std::max(caret.width, 1),
                                      std::max(caret.height, 1));
        NSRect windowRect = [self convertRect:localRect toView:nil];
        if (actualRange)
            *actualRange = MarkedRange(self, @selector(markedRange));
        return [window convertRectToScreen:windowRect];
    }
    if (IMP original = OriginalForView(self, selector)) {
        return reinterpret_cast<NSRect (*)(id, SEL, NSRange, NSRangePointer)>(original)(
            self, selector, range, actualRange);
    }
    return NSZeroRect;
}

NSArray* ValidAttributesForMarkedText(id self, SEL selector)
{
    if (IMP original = OriginalForView(self, selector))
        return reinterpret_cast<NSArray* (*)(id, SEL)>(original)(self, selector);
    return [NSArray array];
}

void InsertTextWithReplacementRange(id self, SEL selector, id text, NSRange replacementRange)
{
    KekDrawIMEState* state = StateForView(self);
    if (state) {
        [state->markedText release];
        state->markedText = nil;
        state->markedSelection = NSMakeRange(0, 0);
        UpdateControlComposition(state);
    }
    id plainText = [text isKindOfClass:[NSAttributedString class]] ? [text string] : text;
    if (IMP original = OriginalForView(self, selector)) {
        reinterpret_cast<void (*)(id, SEL, id, NSRange)>(original)(
            self, selector, plainText, replacementRange);
    }
}

Class InstallTextInputMethodsForView(id view)
{
    Class viewClass = object_getClass(view);
    auto existing = OriginalImplementations().find(viewClass);
    if (existing != OriginalImplementations().end())
        return viewClass;

    struct MethodBridge {
        SEL selector;
        IMP implementation;
    };
    const MethodBridge methods[] = {
        {@selector(setMarkedText:selectedRange:replacementRange:), reinterpret_cast<IMP>(SetMarkedText)},
        {@selector(unmarkText), reinterpret_cast<IMP>(UnmarkText)},
        {@selector(hasMarkedText), reinterpret_cast<IMP>(HasMarkedText)},
        {@selector(markedRange), reinterpret_cast<IMP>(MarkedRange)},
        {@selector(selectedRange), reinterpret_cast<IMP>(SelectedRange)},
        {@selector(attributedSubstringForProposedRange:actualRange:), reinterpret_cast<IMP>(AttributedSubstring)},
        {@selector(firstRectForCharacterRange:actualRange:), reinterpret_cast<IMP>(FirstRectForCharacterRange)},
        {@selector(validAttributesForMarkedText), reinterpret_cast<IMP>(ValidAttributesForMarkedText)},
        {@selector(insertText:replacementRange:), reinterpret_cast<IMP>(InsertTextWithReplacementRange)}
    };

    OriginalMethods originals;
    for (const MethodBridge& bridge : methods) {
        Method method = class_getInstanceMethod(viewClass, bridge.selector);
        if (!method) {
            wxLogError("Cocoa text-input method is unavailable for MyStyledTextEdit.");
            return Nil;
        }
        originals.emplace(bridge.selector, method_getImplementation(method));
    }
    OriginalImplementations().emplace(viewClass, std::move(originals));

    for (const MethodBridge& bridge : methods) {
        Method method = class_getInstanceMethod(viewClass, bridge.selector);
        class_replaceMethod(viewClass, bridge.selector, bridge.implementation,
                            method_getTypeEncoding(method));
    }
    return viewClass;
}

}

void MyStyledTextEditCocoaAttach(MyStyledTextEdit* textEdit)
{
    id view = (id)textEdit->GetHandle();
    if (!view)
        return;

    if (!InstallTextInputMethodsForView(view)) {
        wxLogError("Could not enable macOS inline text input for MyStyledTextEdit.");
        return;
    }

    KekDrawIMEState* state = [[KekDrawIMEState alloc] init];
    state->textEdit = textEdit;
    state->markedText = nil;
    state->markedSelection = NSMakeRange(0, 0);
    objc_setAssociatedObject(view, &s_imeStateKey, state, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    [state release];
}

void MyStyledTextEditCocoaDetach(MyStyledTextEdit* textEdit)
{
    id view = (id)textEdit->GetHandle();
    if (!view)
        return;

    KekDrawIMEState* state = StateForView(view);
    if (!state || state->textEdit != textEdit)
        return;

    state->textEdit->SetCompositionText(L"", 0);
    objc_setAssociatedObject(view, &s_imeStateKey, nil, OBJC_ASSOCIATION_ASSIGN);
}
