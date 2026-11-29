#include "WavetableFormula.h"

#include <cmath>

namespace anyvoc
{
namespace
{
// A small recursive-descent parser for single-variable waveforms.
//
// It is deliberately not a general expression evaluator: no assignment, no
// memory, no user-defined calls, no strings. That keeps the attack surface to
// arithmetic on a number the editor supplies, and it makes "reject the whole
// edit" a safe answer to anything unexpected.
class Parser
{
public:
    Parser (const juce::String& text, double variableValue)
        : source (text), variable (variableValue)
    {
    }

    bool parse (double& result, juce::String& error)
    {
        skipSpace();
        if (atEnd())
        {
            error = "The expression is empty.";
            return false;
        }

        double value = 0.0;
        if (! parseExpression (value))
        {
            error = failure.isNotEmpty() ? failure : "The expression could not be parsed.";
            return false;
        }

        skipSpace();
        if (! atEnd())
        {
            error = "Unexpected \"" + source.substring (position, position + 8).trim()
                    + "\" at position " + juce::String (position + 1) + ".";
            return false;
        }

        if (! std::isfinite (value))
        {
            error = "The expression produced a value that is not finite.";
            return false;
        }

        result = value;
        return true;
    }

private:
    bool atEnd() const { return position >= source.length(); }
    juce::juce_wchar peek() const { return atEnd() ? 0 : source[position]; }

    void skipSpace()
    {
        while (! atEnd() && juce::CharacterFunctions::isWhitespace (peek())) ++position;
    }

    bool fail (const juce::String& message)
    {
        if (failure.isEmpty())
            failure = message + " (position " + juce::String (position + 1) + ")";
        return false;
    }

    bool parseExpression (double& value)
    {
        if (++depth > FormulaExpression::maximumDepth)
        {
            --depth;
            return fail ("The expression nests deeper than "
                         + juce::String (FormulaExpression::maximumDepth) + " levels.");
        }

        const bool ok = parseAdditive (value);
        --depth;
        return ok;
    }

    bool parseAdditive (double& value)
    {
        if (! parseMultiplicative (value)) return false;
        for (;;)
        {
            skipSpace();
            const auto token = peek();
            if (token != '+' && token != '-') return true;
            ++position;
            double right = 0.0;
            if (! parseMultiplicative (right)) return false;
            value = token == '+' ? value + right : value - right;
        }
    }

    bool parseMultiplicative (double& value)
    {
        if (! parseUnary (value)) return false;
        for (;;)
        {
            skipSpace();
            const auto token = peek();
            if (token != '*' && token != '/' && token != '%') return true;
            ++position;
            double right = 0.0;
            if (! parseUnary (right)) return false;
            if (token == '*')
            {
                value *= right;
                continue;
            }
            // Division by zero is an ordinary mistake in a waveform formula, and
            // a clear message beats an infinity that silently becomes silence.
            if (std::abs (right) < 1.0e-12) return fail ("Division by zero.");
            value = token == '/' ? value / right : std::fmod (value, right);
        }
    }

    bool parseUnary (double& value)
    {
        skipSpace();
        if (peek() == '-')
        {
            ++position;
            double inner = 0.0;
            if (! parseUnary (inner)) return false;
            value = -inner;
            return true;
        }
        if (peek() == '+')
        {
            ++position;
            return parseUnary (value);
        }
        return parsePower (value);
    }

    bool parsePower (double& value)
    {
        if (! parsePrimary (value)) return false;
        skipSpace();
        if (peek() != '^') return true;
        // Right associative, and the exponent may itself be signed or a power.
        ++position;
        double exponent = 0.0;
        if (! parseUnary (exponent)) return false;
        const double powered = std::pow (value, exponent);
        if (! std::isfinite (powered)) return fail ("A power overflowed.");
        value = powered;
        return true;
    }

    bool parsePrimary (double& value)
    {
        skipSpace();
        if (atEnd()) return fail ("The expression ends unexpectedly.");

        if (peek() == '(')
        {
            ++position;
            if (! parseExpression (value)) return false;
            skipSpace();
            if (peek() != ')') return fail ("A closing parenthesis is missing.");
            ++position;
            return true;
        }

        if (juce::CharacterFunctions::isDigit (peek()) || peek() == '.')
            return parseNumber (value);

        if (juce::CharacterFunctions::isLetter (peek()) || peek() == '_')
            return parseIdentifier (value);

        return fail ("Unexpected character \"" + juce::String::charToString (peek()) + "\".");
    }

    bool parseNumber (double& value)
    {
        const auto start = position;
        while (! atEnd() && (juce::CharacterFunctions::isDigit (peek()) || peek() == '.')) ++position;

        // Scientific notation: 1e-3, 2.5E6. "2e" alone stays 2 followed by the
        // constant e, which is what somebody writing "2e" probably meant.
        if (! atEnd() && (peek() == 'e' || peek() == 'E'))
        {
            const auto saved = position;
            ++position;
            if (! atEnd() && (peek() == '+' || peek() == '-')) ++position;
            if (! atEnd() && juce::CharacterFunctions::isDigit (peek()))
                while (! atEnd() && juce::CharacterFunctions::isDigit (peek())) ++position;
            else
                position = saved;
        }

        const auto text = source.substring (start, position);
        const double parsed = text.getDoubleValue();
        if (! std::isfinite (parsed)) return fail ("\"" + text + "\" is not a usable number.");
        value = parsed;
        return true;
    }

    bool parseIdentifier (double& value)
    {
        const auto start = position;
        while (! atEnd() && (juce::CharacterFunctions::isLetterOrDigit (peek()) || peek() == '_')) ++position;
        const auto name = source.substring (start, position).toLowerCase();

        skipSpace();
        if (peek() != '(')
        {
            if (name == "t") { value = variable; return true; }
            if (name == "pi") { value = juce::MathConstants<double>::pi; return true; }
            if (name == "tau") { value = juce::MathConstants<double>::twoPi; return true; }
            if (name == "e") { value = juce::MathConstants<double>::euler; return true; }
            return fail ("Unknown name \"" + name + "\". Use t, pi, tau, e or a function call.");
        }

        ++position;  // consume '('
        double first = 0.0, second = 0.0, third = 0.0;
        if (! parseExpression (first)) return false;

        int arguments = 1;
        for (;;)
        {
            skipSpace();
            if (peek() != ',') break;
            ++position;
            double next = 0.0;
            if (! parseExpression (next)) return false;
            if (arguments == 1) second = next;
            else if (arguments == 2) third = next;
            else return fail ("A function takes at most three arguments.");
            ++arguments;
        }

        skipSpace();
        if (peek() != ')') return fail ("A closing parenthesis is missing after \"" + name + "\".");
        ++position;

        double computed = 0.0;
        if (! apply (name, first, second, third, arguments, computed))
            return fail ("\"" + name + "\" does not take " + juce::String (arguments) + " argument(s).");

        if (! std::isfinite (computed))
            return fail ("\"" + name + "\" produced a value that is not finite.");

        value = computed;
        return true;
    }

    static bool apply (const juce::String& name, double first, double second, double third,
                       int arguments, double& result)
    {
        if (arguments == 1)
        {
            if (name == "sin") { result = std::sin (first); return true; }
            if (name == "cos") { result = std::cos (first); return true; }
            if (name == "tan") { result = std::tan (first); return true; }
            if (name == "asin") { result = std::asin (juce::jlimit (-1.0, 1.0, first)); return true; }
            if (name == "acos") { result = std::acos (juce::jlimit (-1.0, 1.0, first)); return true; }
            if (name == "atan") { result = std::atan (first); return true; }
            if (name == "sinh") { result = std::sinh (first); return true; }
            if (name == "cosh") { result = std::cosh (first); return true; }
            if (name == "tanh") { result = std::tanh (first); return true; }
            if (name == "abs") { result = std::abs (first); return true; }
            if (name == "sqrt") { result = std::sqrt (std::abs (first)); return true; }
            if (name == "exp") { result = std::exp (juce::jlimit (-700.0, 700.0, first)); return true; }
            if (name == "log") { result = std::log (std::abs (first) + 1.0e-12); return true; }
            if (name == "log2") { result = std::log2 (std::abs (first) + 1.0e-12); return true; }
            if (name == "log10") { result = std::log10 (std::abs (first) + 1.0e-12); return true; }
            if (name == "floor") { result = std::floor (first); return true; }
            if (name == "ceil") { result = std::ceil (first); return true; }
            if (name == "round") { result = std::round (first); return true; }
            if (name == "trunc") { result = std::trunc (first); return true; }
            if (name == "sign") { result = first > 0.0 ? 1.0 : (first < 0.0 ? -1.0 : 0.0); return true; }
            if (name == "fract") { result = first - std::floor (first); return true; }
            return false;
        }

        if (arguments == 2)
        {
            if (name == "min") { result = juce::jmin (first, second); return true; }
            if (name == "max") { result = juce::jmax (first, second); return true; }
            if (name == "pow") { result = std::pow (std::abs (first), second); return true; }
            return false;
        }

        if (arguments == 3)
        {
            if (name == "clamp")
            {
                result = juce::jlimit (juce::jmin (second, third), juce::jmax (second, third), first);
                return true;
            }
            return false;
        }

        return false;
    }

    const juce::String& source;
    double variable = 0.0;
    int position = 0;
    int depth = 0;
    juce::String failure;
};
}

bool FormulaExpression::validate (const juce::String& expression, juce::String& error)
{
    if (expression.trim().isEmpty())
    {
        error = "Enter an expression that uses t for the phase.";
        return false;
    }

    if (expression.length() > maximumLength)
    {
        error = "The expression is longer than " + juce::String (maximumLength) + " characters.";
        return false;
    }

    // Two probes catch the syntax problems people actually make. Neither can
    // hang: the parser is bounded and contains no loops of its own.
    for (const double probe : { 0.0, 0.375 })
    {
        double value = 0.0;
        Parser parser (expression, probe);
        if (! parser.parse (value, error)) return false;
    }

    error.clear();
    return true;
}

bool FormulaExpression::evaluate (const juce::String& expression, double value,
                                  double& result, juce::String& error)
{
    Parser parser (expression, value);
    return parser.parse (result, error);
}
}
