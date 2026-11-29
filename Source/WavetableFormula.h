#pragma once

#include <JuceHeader.h>

namespace anyvoc
{
/** Parses and evaluates the wavetable editor's waveform formulas.

    The language is a single variable, `t`, in [0,1) with the constants pi, tau
    and e, the operators + - * / % ^, parentheses, and a fixed function table
    (sin, cos, tan, asin, acos, atan, sinh, cosh, tanh, abs, sqrt, exp, log,
    log2, log10, floor, ceil, round, trunc, sign, fract, min, max, pow, clamp).

    Everything here is bounded: the text is capped at 512 characters, nesting at
    32 levels, and there are no loops, no assignment, no memory and no allocation
    during a parse. A parse either returns a finite number or a message.
*/
class FormulaExpression
{
public:
    static constexpr int maximumLength = 512;
    static constexpr int maximumDepth = 32;

    /** Checks the syntax without evaluating. `error` is empty on success. */
    static bool validate (const juce::String& expression, juce::String& error);

    /** Evaluates at `value`, which the caller supplies as `t`. */
    static bool evaluate (const juce::String& expression, double value,
                          double& result, juce::String& error);
};
}
