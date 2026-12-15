#include "ui/EffectDisplays.h"

#include "fx/Effects.h"
#include "ui/EffectSpecs.h"

namespace syntra
{
namespace
{
    using fx::Biquad;
    using fx::CompressorFx;
    using fx::GateFx;
    using fx::LimiterFx;
    using fx::ParametricEq;

    constexpr double kLowestFrequency = 20.0;
    constexpr double kHighestFrequency = 20000.0;
    constexpr float kHandleRadius = 8.0f;
    constexpr float kHandleReach = 15.0f;
    constexpr juce::uint32 kWheelPauseMs = 700;
    constexpr float kLabelHeight = 16.0f;

    enum EqType
    {
        eqOff,
        eqPeak,
        eqLowShelf,
        eqHighShelf,
        eqLowCut,
        eqHighCut
    };

    double toDb (double gain) { return 20.0 * std::log10 (juce::jmax (1.0e-6, gain)); }
    double fromDb (double db) { return std::pow (10.0, db / 20.0); }

    double getSampleRateOf (const juce::AudioProcessor& processor)
    {
        return processor.getSampleRate() > 0.0 ? processor.getSampleRate() : 48000.0;
    }

    juce::String formatFrequency (double frequency)
    {
        return frequency >= 1000.0 ? juce::String (frequency / 1000.0, 2) + " kHz" : juce::String (juce::roundToInt (frequency)) + " Hz";
    }

    juce::String formatDb (double db) { return (db > 0.0 ? "+" : "") + juce::String (db, 1) + " dB"; }

    double roundFrequency (double frequency)
    {
        const double step = std::pow (10.0, std::floor (std::log10 (frequency)) - 1.0);
        return std::round (frequency / step) * step;
    }

    class EqDisplay final : public ResponseDisplay
    {
    public:
        explicit EqDisplay (ParameterHost& h) : ResponseDisplay (h, {-24.0, 24.0}) {}

        int getNumHandles() const override { return ParametricEq::kNumBands; }

        Handle getHandle (BuiltinProcessor& processor, int index) const override
        {
            const int type = getType (processor, index);
            const double frequency = getPlainValue (processor, getEqBandId (index, "freq"));
            const double gain = getPlainValue (processor, getEqBandId (index, "gain"));
            const double width = getPlainValue (processor, getEqBandId (index, "q"));
            const bool cuts = type == eqLowCut || type == eqHighCut;
            Handle handle;
            handle.frequency = frequency;
            handle.active = type != eqOff;
            handle.db = !handle.active ? 0.0 : (cuts ? toDb (width) : gain);
            handle.text = formatFrequency (frequency) + (handle.active && !cuts ? "  " + formatDb (gain) : juce::String());
            return handle;
        }

    private:
        static int getType (BuiltinProcessor& processor, int index)
        {
            return juce::roundToInt (getPlainValue (processor, getEqBandId (index, "type")));
        }

        static void setType (BuiltinProcessor& processor, int index, int type)
        {
            setPlainValue (processor, getEqBandId (index, "type"), static_cast<float> (type));
        }

        static int getNaturalType (int index)
        {
            if (index == 0)
                return eqLowShelf;

            return index == ParametricEq::kNumBands - 1 ? eqHighShelf : eqPeak;
        }

        static Biquad::Type toFilterType (int type)
        {
            const std::array<Biquad::Type, 6> types{Biquad::Type::Peak,      Biquad::Type::Peak,   Biquad::Type::LowShelf,
                                                    Biquad::Type::HighShelf, Biquad::Type::LowCut, Biquad::Type::HighCut};
            return types[static_cast<size_t> (juce::jlimit (0, 5, type))];
        }

        std::function<double (double)> createResponse (BuiltinProcessor& processor) const override
        {
            const double rate = getSampleRateOf (processor);
            std::vector<Biquad> filters;
            for (int i = 0; i < ParametricEq::kNumBands; ++i)
            {
                const int type = getType (processor, i);
                if (type == eqOff)
                    continue;

                Biquad filter;
                filter.set (toFilterType (type), rate, getPlainValue (processor, getEqBandId (i, "freq")),
                            getPlainValue (processor, getEqBandId (i, "q")), getPlainValue (processor, getEqBandId (i, "gain")));
                filters.push_back (filter);
            }

            const double output = getPlainValue (processor, "output");
            return [filters, output, rate] (double frequency)
            {
                double db = output;
                for (const Biquad& filter : filters)
                {
                    db += filter.magnitudeDb (juce::jmin (frequency, rate * 0.49), rate);
                }
                return db;
            };
        }

        void moveHandle (BuiltinProcessor& processor, int index, double frequency, double db) override
        {
            if (getType (processor, index) == eqOff)
            {
                setType (processor, index, getNaturalType (index));
            }

            const int type = getType (processor, index);
            const bool cuts = type == eqLowCut || type == eqHighCut;
            setPlainValue (processor, getEqBandId (index, "freq"), static_cast<float> (frequency));
            setPlainValue (processor, getEqBandId (index, cuts ? "q" : "gain"), static_cast<float> (cuts ? fromDb (db) : db));
        }

        void resetHandle (BuiltinProcessor& processor, int index) override
        {
            for (const char* id : {"type", "freq", "gain", "q"})
            {
                juce::RangedAudioParameter* parameter = processor.getParameterState().getParameter (getEqBandId (index, id));
                parameter->setValueNotifyingHost (parameter->getDefaultValue());
            }
        }

        void changeWidth (BuiltinProcessor& processor, int index, float steps) override
        {
            const juce::String id = getEqBandId (index, "q");
            setPlainValue (processor, id, juce::jlimit (0.1f, 18.0f, getPlainValue (processor, id) * std::pow (1.25f, steps)));
        }

        int findFreeHandle (BuiltinProcessor& processor, double frequency) const override
        {
            int best = -1;
            double bestDistance = 0.0;
            for (int i = 0; i < ParametricEq::kNumBands; ++i)
            {
                const double distance = std::abs (std::log (getHandle (processor, i).frequency / frequency));
                if (getType (processor, i) != eqOff || (best >= 0 && distance >= bestDistance))
                    continue;

                best = i;
                bestDistance = distance;
            }

            return best;
        }

        juce::Colour getHandleColour (int index) const override
        {
            return juce::Colour::fromHSV (static_cast<float> (index) / static_cast<float> (ParametricEq::kNumBands), 0.55f, 0.95f, 1.0f);
        }

        void showHandleMenu (int index) override
        {
            BuiltinProcessor* processor = host.getProcessor();
            if (processor == nullptr)
                return;

            const juce::AudioParameterChoice* types =
                dynamic_cast<juce::AudioParameterChoice*> (processor->getParameterState().getParameter (getEqBandId (index, "type")));
            const juce::Component::SafePointer<EqDisplay> self (this);
            const int current = getType (*processor, index);
            juce::PopupMenu menu;
            for (int type = 0; type < types->choices.size(); ++type)
            {
                menu.addItem (juce::translate (types->choices[type]), true, type == current,
                              [self, index, type]
                              {
                                  if (self != nullptr)
                                  {
                                      self->changeType (index, type);
                                  }
                              });
            }
            menu.showMenuAsync (juce::PopupMenu::Options().withMousePosition().withParentComponent (getTopLevelComponent()));
        }

        void changeType (int index, int type)
        {
            BuiltinProcessor* processor = host.getProcessor();
            if (processor == nullptr)
                return;

            host.beginChange (TRANS ("Change effect"), false);
            setType (*processor, index, type);
            host.commitChange();
            refresh();
        }
    };

    class FilterDisplay final : public ResponseDisplay
    {
    public:
        explicit FilterDisplay (ParameterHost& h) : ResponseDisplay (h, {-36.0, 24.0}) {}

        int getPreferredHeight() const override { return 170; }
        int getNumHandles() const override { return 1; }

        Handle getHandle (BuiltinProcessor& processor, int) const override
        {
            Handle handle;
            handle.frequency = getPlainValue (processor, "cutoff");
            handle.db = toDb (getPlainValue (processor, "resonance"));
            handle.text = formatFrequency (handle.frequency);
            return handle;
        }

    private:
        std::function<double (double)> createResponse (BuiltinProcessor& processor) const override
        {
            const double rate = getSampleRateOf (processor);
            const double limit = rate * 0.45;
            const double cutoff = juce::jmin (limit, static_cast<double> (getPlainValue (processor, "cutoff")));
            const double resonance = getPlainValue (processor, "resonance");
            const int mode = juce::roundToInt (getPlainValue (processor, "mode"));
            return [rate, cutoff, resonance, mode] (double frequency)
            {
                const double pi = juce::MathConstants<double>::pi;
                const double w = std::tan (pi * juce::jmin (frequency, rate * 0.49) / rate) / std::tan (pi * cutoff / rate);
                const double size = std::sqrt (juce::square (1.0 - w * w) + juce::square (w / resonance));
                const double top = mode == 0 ? 1.0 : (mode == 1 ? w * w : w);
                return toDb (top / size);
            };
        }

        void moveHandle (BuiltinProcessor& processor, int, double frequency, double db) override
        {
            setPlainValue (processor, "cutoff", static_cast<float> (frequency));
            setPlainValue (processor, "resonance", static_cast<float> (fromDb (db)));
        }

        void resetHandle (BuiltinProcessor& processor, int) override
        {
            for (const char* id : {"cutoff", "resonance"})
            {
                juce::RangedAudioParameter* parameter = processor.getParameterState().getParameter (id);
                parameter->setValueNotifyingHost (parameter->getDefaultValue());
            }
        }

        void changeWidth (BuiltinProcessor& processor, int, float steps) override
        {
            setPlainValue (processor, "resonance",
                           juce::jlimit (0.3f, 10.0f, getPlainValue (processor, "resonance") * std::pow (1.25f, steps)));
        }
    };

    class DynamicsDisplay final : public EffectDisplay
    {
    public:
        DynamicsDisplay (ParameterHost& h, const juce::String& type) : EffectDisplay (h), typeId (type)
        {
            setMouseCursor (juce::MouseCursor::LeftRightResizeCursor);
        }

        void paint (juce::Graphics& g) override
        {
            const juce::Rectangle<float> frame = paintFrame (g);
            BuiltinProcessor* processor = host.getProcessor();
            if (processor == nullptr)
                return;

            paintCurve (g, *processor, getCurveArea (frame));
            if (hasHistory())
            {
                paintHistory (g, frame.withTrimmedLeft (getCurveArea (frame).getWidth() + 1.0f));
            }
        }

        void mouseDown (const juce::MouseEvent& event) override
        {
            dragging = event.mods.isLeftButtonDown() && getCurveArea (getFrame()).contains (event.position);
            if (!dragging)
                return;

            host.beginChange (typeId == LimiterFx::kTypeId ? TRANS ("Change ceiling") : TRANS ("Change threshold"), false);
            follow (event);
        }

        void mouseDrag (const juce::MouseEvent& event) override
        {
            if (dragging)
            {
                follow (event);
            }
        }

        void mouseUp (const juce::MouseEvent&) override
        {
            if (std::exchange (dragging, false))
            {
                host.commitChange();
            }
        }

    private:
        static constexpr int kHistorySize = 120;
        static constexpr int kPeakSize = 24;
        static constexpr float kLowestDb = -60.0f;
        static constexpr float kHistoryDb = 24.0f;

        bool hasHistory() const { return typeId != GateFx::kTypeId; }
        juce::Rectangle<float> getFrame() const { return getLocalBounds().toFloat(); }

        juce::Rectangle<float> getCurveArea (juce::Rectangle<float> frame) const
        {
            return hasHistory() ? frame.withWidth (juce::jmin (frame.getWidth() * 0.5f, frame.getHeight() * 1.4f)) : frame;
        }

        float getLevel (BuiltinProcessor& processor, float input) const
        {
            if (typeId == LimiterFx::kTypeId)
                return juce::jmin (input + getPlainValue (processor, "gain"), getPlainValue (processor, "ceiling"));

            const float threshold = getPlainValue (processor, "threshold");
            if (typeId == GateFx::kTypeId)
                return input < threshold ? input + getPlainValue (processor, "range") : input;

            const float over = input - threshold;
            const float knee = getPlainValue (processor, "knee");
            const float strength = 1.0f - 1.0f / juce::jmax (1.0f, getPlainValue (processor, "ratio"));
            float reduction = 0.0f;
            if (2.0f * over > knee)
            {
                reduction = over * strength;
            }
            else if (knee > 0.0f && 2.0f * over > -knee)
            {
                reduction = strength * juce::square (over + knee / 2.0f) / (2.0f * knee);
            }
            return input - reduction + getPlainValue (processor, "makeup");
        }

        static float getX (juce::Rectangle<float> area, float db) { return juce::jmap (db, kLowestDb, 0.0f, area.getX(), area.getRight()); }
        static float getY (juce::Rectangle<float> area, float db)
        {
            return juce::jmap (db, kLowestDb, 0.0f, area.getBottom(), area.getY());
        }

        void follow (const juce::MouseEvent& event)
        {
            BuiltinProcessor* processor = host.getProcessor();
            if (processor == nullptr)
                return;

            const juce::Rectangle<float> area = getCurveArea (getFrame());
            const float proportion = typeId == LimiterFx::kTypeId ? 1.0f - event.position.y / area.getHeight()
                                                                  : (event.position.x - area.getX()) / area.getWidth();
            const float db = juce::jmap (juce::jlimit (0.0f, 1.0f, proportion), kLowestDb, 0.0f);
            setPlainValue (*processor, typeId == LimiterFx::kTypeId ? "ceiling" : "threshold",
                           typeId == LimiterFx::kTypeId ? juce::jmax (-24.0f, db) : db);
            refresh();
        }

        void paintCurve (juce::Graphics& g, BuiltinProcessor& processor, juce::Rectangle<float> area) const
        {
            const juce::Graphics::ScopedSaveState state (g);
            g.reduceClipRegion (area.toNearestInt());
            g.setColour (findColour (themeGrid));
            for (float db = -48.0f; db < 0.0f; db += 12.0f)
            {
                g.drawVerticalLine (juce::roundToInt (getX (area, db)), area.getY(), area.getBottom());
                g.drawHorizontalLine (juce::roundToInt (getY (area, db)), area.getX(), area.getRight());
            }

            const std::array<float, 2> dashes{4.0f, 4.0f};
            g.setColour (findColour (themeTextDim).withAlpha (0.6f));
            g.drawDashedLine ({getX (area, kLowestDb), getY (area, kLowestDb), getX (area, 0.0f), getY (area, 0.0f)}, dashes.data(), 2);
            const bool limits = typeId == LimiterFx::kTypeId;
            const float edge = getPlainValue (processor, limits ? "ceiling" : "threshold");
            const juce::Line<float> line = limits ? juce::Line<float> (area.getX(), getY (area, edge), area.getRight(), getY (area, edge))
                                                  : juce::Line<float> (getX (area, edge), area.getY(), getX (area, edge), area.getBottom());
            g.setColour (findColour (themeWarning));
            g.drawDashedLine (line, dashes.data(), 2, 1.5f);

            juce::Path curve;
            for (float db = kLowestDb; db <= 0.0f; db += 0.5f)
            {
                const juce::Point<float> point (getX (area, db),
                                                juce::jmin (area.getBottom() + 4.0f, getY (area, getLevel (processor, db))));
                if (juce::approximatelyEqual (db, kLowestDb))
                {
                    curve.startNewSubPath (point);
                }
                else
                {
                    curve.lineTo (point);
                }
            }
            g.setColour (findColour (themeAccent));
            g.strokePath (curve, juce::PathStrokeType (2.0f));
            g.setColour (findColour (themeTextDim));
            g.setFont (juce::FontOptions (11.0f));
            g.drawText (TRANS ("quiet"), area.reduced (6.0f, 3.0f), juce::Justification::bottomLeft);
            g.drawText (TRANS ("loud"), area.reduced (6.0f, 3.0f), juce::Justification::bottomRight);
        }

        void paintHistory (juce::Graphics& g, juce::Rectangle<float> area) const
        {
            g.setColour (findColour (themeGridStrong));
            g.drawVerticalLine (juce::roundToInt (area.getX()), area.getY(), area.getBottom());
            g.setColour (findColour (themeGrid));
            for (float db = 6.0f; db < kHistoryDb; db += 6.0f)
            {
                g.drawHorizontalLine (juce::roundToInt (area.getY() + area.getHeight() * db / kHistoryDb), area.getX(), area.getRight());
            }

            juce::Path shape;
            shape.startNewSubPath (area.getTopLeft());
            for (int i = 0; i < kHistorySize; ++i)
            {
                const float value = history[static_cast<size_t> ((historyStart + i) % kHistorySize)];
                const float x = area.getX() + area.getWidth() * static_cast<float> (i) / static_cast<float> (kHistorySize - 1);
                shape.lineTo (x, area.getY() + area.getHeight() * juce::jmin (1.0f, value / kHistoryDb));
            }
            shape.lineTo (area.getTopRight());
            shape.closeSubPath();
            g.setColour (findColour (themeWarning).withAlpha (0.3f));
            g.fillPath (shape);
            g.setColour (findColour (themeWarning));
            g.strokePath (shape, juce::PathStrokeType (1.2f));

            float current = 0.0f;
            for (int i = kHistorySize - kPeakSize; i < kHistorySize; ++i)
            {
                current = juce::jmax (current, history[static_cast<size_t> ((historyStart + i) % kHistorySize)]);
            }
            g.setColour (findColour (themeText));
            g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
            g.drawText (TRANS ("Turned down") + ": " + juce::String (current, 1) + " dB", area.reduced (8.0f, 5.0f),
                        juce::Justification::bottomRight);
        }

        bool advance (BuiltinProcessor& processor) override
        {
            if (!hasHistory())
                return false;

            const CompressorFx* compressor = dynamic_cast<const CompressorFx*> (&processor);
            const LimiterFx* limiter = dynamic_cast<const LimiterFx*> (&processor);
            const float value =
                compressor != nullptr ? compressor->getGainReductionDb() : (limiter != nullptr ? limiter->getGainReductionDb() : 0.0f);
            history[static_cast<size_t> (historyStart)] = juce::jmax (0.0f, value);
            historyStart = (historyStart + 1) % kHistorySize;
            const bool quiet = std::all_of (history.begin(), history.end(), [] (float item) { return item < 0.01f; });
            return !std::exchange (wasQuiet, quiet) || !quiet;
        }

        juce::String typeId;
        std::array<float, static_cast<size_t> (kHistorySize)> history{};
        int historyStart = 0;
        bool wasQuiet = true;
        bool dragging = false;
    };

    class WaveDisplay final : public EffectDisplay
    {
    public:
        WaveDisplay (ParameterHost& h, const juce::String& type) : EffectDisplay (h), typeId (type) {}

        void paint (juce::Graphics& g) override
        {
            const juce::Rectangle<float> area = paintFrame (g);
            BuiltinProcessor* processor = host.getProcessor();
            if (processor == nullptr)
                return;

            g.setColour (findColour (themeGrid));
            g.drawHorizontalLine (juce::roundToInt (area.getCentreY()), area.getX(), area.getRight());
            const bool moves = typeId == "chorus" || typeId == "flanger" || typeId == "phaser";
            if (!moves)
            {
                g.setColour (findColour (themeTextDim).withAlpha (0.6f));
                strokeWave (g, area, [] (float x) { return getTone (x); });
            }
            g.setColour (findColour (themeAccent));
            strokeWave (g, area, createShape (*processor, moves));
            g.setColour (findColour (themeTextDim));
            g.setFont (juce::FontOptions (11.0f));
            g.drawText (moves ? TRANS ("Movement over 4 seconds") : TRANS ("Grey: before, coloured: after"), area.reduced (8.0f, 4.0f),
                        juce::Justification::bottomLeft);
        }

    private:
        static constexpr int kSteps = 600;

        static float getTone (float x) { return 0.75f * std::sin (x * juce::MathConstants<float>::twoPi * 2.0f); }

        static float distort (float value, int mode)
        {
            if (mode == 1)
                return juce::jlimit (-1.0f, 1.0f, value);
            if (mode == 3)
                return value >= 0.0f ? std::tanh (value) : std::tanh (0.5f * value) * 0.9f;
            if (mode != 2)
                return std::tanh (value);

            while (std::abs (value) > 1.0f)
            {
                value = value > 0.0f ? 2.0f - value : -2.0f - value;
            }
            return value;
        }

        std::function<float (float)> createShape (BuiltinProcessor& processor, bool moves) const
        {
            if (moves)
            {
                const float rate = getPlainValue (processor, "rate");
                const float depth = getPlainValue (processor, "depth");
                return [rate, depth] (float x) { return 0.85f * depth * std::sin (x * 4.0f * rate * juce::MathConstants<float>::twoPi); };
            }
            if (typeId == "distortion")
            {
                const float drive = juce::Decibels::decibelsToGain (getPlainValue (processor, "drive"));
                const int mode = juce::roundToInt (getPlainValue (processor, "mode"));
                return [drive, mode] (float x) { return 0.9f * distort (getTone (x) * drive, mode); };
            }

            const float levels = std::pow (2.0f, getPlainValue (processor, "bits") - 1.0f);
            const float hold = juce::jmax (1.0f, getPlainValue (processor, "downsample")) / 220.0f;
            const float mix = getPlainValue (processor, "mix");
            return [levels, hold, mix] (float x)
            {
                const float crushed = std::round (getTone (std::floor (x / hold) * hold) * levels) / levels;
                return getTone (x) * (1.0f - mix) + crushed * mix;
            };
        }

        static void strokeWave (juce::Graphics& g, juce::Rectangle<float> area, const std::function<float (float)>& shape)
        {
            juce::Path path;
            for (int i = 0; i <= kSteps; ++i)
            {
                const float x = static_cast<float> (i) / static_cast<float> (kSteps);
                const juce::Point<float> point (area.getX() + x * area.getWidth(),
                                                area.getCentreY() - shape (x) * area.getHeight() * 0.45f);
                if (i == 0)
                {
                    path.startNewSubPath (point);
                }
                else
                {
                    path.lineTo (point);
                }
            }
            g.strokePath (path, juce::PathStrokeType (1.8f));
        }

        juce::String typeId;
    };

    class EchoDisplay final : public EffectDisplay
    {
    public:
        EchoDisplay (UiContext& c, ParameterHost& h, bool room) : EffectDisplay (h), context (c), isRoom (room) {}

        void paint (juce::Graphics& g) override
        {
            const juce::Rectangle<float> area = paintFrame (g);
            BuiltinProcessor* processor = host.getProcessor();
            if (processor == nullptr)
                return;

            g.setFont (juce::FontOptions (11.0f));
            for (int second = 1; second < juce::roundToInt (kSeconds); ++second)
            {
                const float x = area.getX() + area.getWidth() * static_cast<float> (second) / kSeconds;
                g.setColour (findColour (themeGrid));
                g.drawVerticalLine (juce::roundToInt (x), area.getY(), area.getBottom());
                g.setColour (findColour (themeTextDim));
                g.drawText (juce::String (second) + " s", juce::Rectangle<float> (x + 4.0f, area.getY() + 2.0f, 40.0f, 14.0f),
                            juce::Justification::centredLeft);
            }
            paintBar (g, area, 0.0f, getPlainValue (*processor, "dry"), 0, findColour (themeText));
            if (isRoom)
            {
                paintRoom (g, area, *processor);
            }
            else
            {
                paintEchoes (g, area, *processor);
            }
        }

    private:
        static constexpr float kSeconds = 4.0f;

        bool advance (BuiltinProcessor&) override
        {
            return std::exchange (shownTempo, context.project.getBpm()) != context.project.getBpm();
        }

        static void paintBar (juce::Graphics& g, juce::Rectangle<float> area, float seconds, float level, int side, juce::Colour colour)
        {
            const float half = area.getHeight() * 0.44f * level;
            const float x = area.getX() + 5.0f + (area.getWidth() - 10.0f) * seconds / kSeconds;
            const float top = side > 0 ? area.getCentreY() : area.getCentreY() - half;
            const float bottom = side < 0 ? area.getCentreY() : area.getCentreY() + half;
            g.setColour (colour);
            g.fillRoundedRectangle (x - 2.0f, top, 4.0f, juce::jmax (1.0f, bottom - top), 1.5f);
        }

        void paintEchoes (juce::Graphics& g, juce::Rectangle<float> area, BuiltinProcessor& processor) const
        {
            const std::array<double, 11> beats{0.125, 0.25, 0.375, 1.0 / 3.0, 0.5, 0.75, 2.0 / 3.0, 1.0, 1.5, 2.0, 4.0};
            const bool synced = getPlainValue (processor, "sync") > 0.5f;
            const int division = juce::jlimit (0, 10, juce::roundToInt (getPlainValue (processor, "division")));
            const double gap = synced ? beats[static_cast<size_t> (division)] * 60.0 / juce::jmax (1.0, context.project.getBpm())
                                      : getPlainValue (processor, "time") * 0.001;
            const float spacing = juce::jmax (0.001f, static_cast<float> (gap));
            const float feedback = getPlainValue (processor, "feedback");
            const bool alternates = getPlainValue (processor, "pingpong") > 0.5f;
            float level = getPlainValue (processor, "wet");
            int side = -1;
            for (float time = spacing; time < kSeconds && level > 0.005f; time += spacing)
            {
                paintBar (g, area, time, level, alternates ? side : 0, findColour (themeAccent));
                level *= feedback;
                side = -side;
            }
            if (alternates)
            {
                g.setColour (findColour (themeTextDim));
                g.drawText (TRANS ("left"), area.reduced (6.0f, 18.0f), juce::Justification::topRight);
                g.drawText (TRANS ("right"), area.reduced (6.0f, 4.0f), juce::Justification::bottomRight);
            }
        }

        void paintRoom (juce::Graphics& g, juce::Rectangle<float> area, BuiltinProcessor& processor) const
        {
            const float feedback = getPlainValue (processor, "size") * 0.28f + 0.7f;
            const bool frozen = getPlainValue (processor, "freeze") > 0.5f;
            const float start = getPlainValue (processor, "predelay") * 0.001f;
            const float wet = getPlainValue (processor, "wet");
            const float length = 0.035f * 3.0f / -std::log10 (feedback);
            juce::Path top;
            juce::Path bottom;
            const float left = area.getX() + 5.0f;
            const float width = area.getWidth() - 10.0f;
            top.startNewSubPath (left + width * start / kSeconds, area.getCentreY());
            bottom.startNewSubPath (left + width * start / kSeconds, area.getCentreY());
            for (float time = start; time <= kSeconds; time += kSeconds / 200.0f)
            {
                const float level = frozen ? wet : wet * std::pow (10.0f, -3.0f * (time - start) / length);
                top.lineTo (left + width * time / kSeconds, area.getCentreY() - area.getHeight() * 0.44f * level);
                bottom.lineTo (left + width * time / kSeconds, area.getCentreY() + area.getHeight() * 0.44f * level);
            }
            for (juce::Path* half : {&top, &bottom})
            {
                half->lineTo (left + width, area.getCentreY());
                half->closeSubPath();
                g.setColour (findColour (themeAccent).withAlpha (0.3f));
                g.fillPath (*half);
                g.setColour (findColour (themeAccent));
                g.strokePath (*half, juce::PathStrokeType (1.2f));
            }
        }

        UiContext& context;
        bool isRoom;
        double shownTempo = 0.0;
    };
} // namespace

void EffectDisplay::refresh()
{
    BuiltinProcessor* processor = host.getProcessor();
    if (processor == nullptr)
        return;

    std::vector<float> values;
    values.reserve (static_cast<size_t> (processor->getParameters().size()));
    for (const juce::AudioProcessorParameter* parameter : processor->getParameters())
    {
        values.push_back (parameter->getValue());
    }
    const bool moving = advance (*processor);
    if (values != shownValues || moving)
    {
        shownValues = std::move (values);
        repaint();
    }
}

juce::Rectangle<float> EffectDisplay::paintFrame (juce::Graphics& g) const
{
    const juce::Rectangle<float> area = getLocalBounds().toFloat();
    g.setColour (findColour (themeCanvas));
    g.fillRoundedRectangle (area, 5.0f);
    return area;
}

std::unique_ptr<EffectDisplay> createEffectDisplay (const juce::String& typeId, UiContext& context, ParameterHost& host)
{
    if (typeId == ParametricEq::kTypeId)
        return std::make_unique<EqDisplay> (host);
    if (typeId == fx::FilterFx::kTypeId)
        return std::make_unique<FilterDisplay> (host);
    if (typeId == CompressorFx::kTypeId || typeId == LimiterFx::kTypeId || typeId == GateFx::kTypeId)
        return std::make_unique<DynamicsDisplay> (host, typeId);
    if (typeId == fx::DelayFx::kTypeId || typeId == fx::ReverbFx::kTypeId)
        return std::make_unique<EchoDisplay> (context, host, typeId == fx::ReverbFx::kTypeId);

    const juce::StringArray waves{"distortion", "bitcrusher", "chorus", "flanger", "phaser"};
    return waves.contains (typeId) ? std::make_unique<WaveDisplay> (host, typeId) : nullptr;
}

ResponseDisplay::ResponseDisplay (ParameterHost& h, Range r) : EffectDisplay (h), range (r) {}

juce::Rectangle<float> ResponseDisplay::getPlotArea() const { return getLocalBounds().toFloat().withTrimmedBottom (kLabelHeight); }

juce::Point<float> ResponseDisplay::getPosition (double frequency, double db) const
{
    const juce::Rectangle<float> area = getPlotArea();
    const double across = std::log (frequency / kLowestFrequency) / std::log (kHighestFrequency / kLowestFrequency);
    const double down = (range.highestDb - db) / (range.highestDb - range.lowestDb);
    return {area.getX() + static_cast<float> (across) * area.getWidth(), area.getY() + static_cast<float> (down) * area.getHeight()};
}

double ResponseDisplay::getFrequencyAt (float x) const
{
    const juce::Rectangle<float> area = getPlotArea();
    const double across = juce::jlimit (0.0f, 1.0f, (x - area.getX()) / juce::jmax (1.0f, area.getWidth()));
    return kLowestFrequency * std::pow (kHighestFrequency / kLowestFrequency, across);
}

double ResponseDisplay::getDbAt (float y) const
{
    const juce::Rectangle<float> area = getPlotArea();
    const double down = juce::jlimit (0.0f, 1.0f, (y - area.getY()) / juce::jmax (1.0f, area.getHeight()));
    return range.highestDb - down * (range.highestDb - range.lowestDb);
}

juce::Point<float> ResponseDisplay::getHandlePosition (int index) const
{
    BuiltinProcessor* processor = host.getProcessor();
    if (processor == nullptr)
        return {};

    const Handle handle = getHandle (*processor, index);
    return getPosition (handle.frequency, juce::jlimit (range.lowestDb, range.highestDb, handle.db));
}

int ResponseDisplay::findHandleAt (juce::Point<float> position) const
{
    int best = -1;
    float bestDistance = kHandleReach;
    for (int i = 0; i < getNumHandles(); ++i)
    {
        const float distance = getHandlePosition (i).getDistanceFrom (position) - (i == selected ? 1.0f : 0.0f);
        if (distance < bestDistance)
        {
            best = i;
            bestDistance = distance;
        }
    }

    return best;
}

void ResponseDisplay::select (int index)
{
    if (std::exchange (selected, index) == index)
        return;

    repaint();
    juce::NullCheckedInvocation::invoke (onHandleSelected, index);
}

void ResponseDisplay::setHovered (int index)
{
    if (std::exchange (hovered, index) == index)
        return;

    setMouseCursor (index >= 0 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
    repaint();
}

void ResponseDisplay::mouseMove (const juce::MouseEvent& event) { setHovered (findHandleAt (event.position)); }

void ResponseDisplay::mouseExit (const juce::MouseEvent&) { setHovered (-1); }

void ResponseDisplay::mouseDown (const juce::MouseEvent& event)
{
    const int index = findHandleAt (event.position);
    if (index < 0 || event.mods.isMiddleButtonDown())
        return;

    select (index);
    if (event.mods.isPopupMenu())
    {
        showHandleMenu (index);
        return;
    }

    dragged = index;
    dragPosition = getHandlePosition (index);
    lastMouse = event.position;
}

void ResponseDisplay::mouseDrag (const juce::MouseEvent& event)
{
    if (dragged < 0)
        return;
    if (!std::exchange (changing, true))
    {
        host.beginChange (TRANS ("Change effect"), false);
    }

    const juce::Point<float> delta = event.position - std::exchange (lastMouse, event.position);
    dragPosition = getPlotArea().getConstrainedPoint (dragPosition + delta * (event.mods.isShiftDown() ? kFineFactor : 1.0f));
    moveTo (dragged, dragPosition, event.mods);
}

void ResponseDisplay::mouseUp (const juce::MouseEvent&)
{
    dragged = -1;
    if (std::exchange (changing, false))
    {
        host.commitChange();
    }
}

void ResponseDisplay::moveTo (int index, juce::Point<float> position, const juce::ModifierKeys& mods)
{
    BuiltinProcessor* processor = host.getProcessor();
    if (processor == nullptr)
        return;

    const double frequency = getFrequencyAt (position.x);
    const double db = getDbAt (position.y);
    moveHandle (*processor, index, mods.isCommandDown() ? roundFrequency (frequency) : frequency,
                mods.isCommandDown() ? std::round (db) : db);
    refresh();
}

void ResponseDisplay::mouseDoubleClick (const juce::MouseEvent& event)
{
    BuiltinProcessor* processor = host.getProcessor();
    if (processor == nullptr || !event.mods.isLeftButtonDown())
        return;

    const int index = findHandleAt (event.position);
    const int added = index < 0 ? findFreeHandle (*processor, getFrequencyAt (event.position.x)) : -1;
    if (index < 0 && added < 0)
        return;

    host.beginChange (TRANS ("Change effect"), false);
    if (index >= 0)
    {
        resetHandle (*processor, index);
    }
    else
    {
        moveTo (added, getPlotArea().getConstrainedPoint (event.position), {});
        select (added);
    }
    host.commitChange();
    refresh();
}

void ResponseDisplay::mouseWheelMove (const juce::MouseEvent& event, const juce::MouseWheelDetails& wheel)
{
    BuiltinProcessor* processor = host.getProcessor();
    const int index = dragged >= 0 ? dragged : findHandleAt (event.position);
    if (processor == nullptr || index < 0 || juce::approximatelyEqual (wheel.deltaY, 0.0f))
        return;

    const bool continues = juce::Time::getMillisecondCounter() - lastWheelTime < kWheelPauseMs && index == selected;
    lastWheelTime = juce::Time::getMillisecondCounter();
    select (index);
    const float steps = wheel.deltaY * 4.0f * (event.mods.isShiftDown() ? kFineFactor : 1.0f);
    if (changing)
    {
        changeWidth (*processor, index, steps);
        refresh();
        return;
    }

    host.beginChange (TRANS ("Change effect"), continues);
    changeWidth (*processor, index, steps);
    host.commitChange();
    refresh();
}

void ResponseDisplay::addKeyTargets (juce::Component& owner, std::vector<KeyTarget>& targets)
{
    for (int i = 0; i < getNumHandles() && getNumHandles() > 1; ++i)
    {
        const juce::Point<int> centre = getHandlePosition (i).toInt();
        const juce::Rectangle<int> area = juce::Rectangle<int> (22, 22).withCentre (centre);
        targets.push_back ({this, owner.getLocalArea (this, area), [this, i] { select (i); }, {}, {}});
    }
}

void ResponseDisplay::paintGrid (juce::Graphics& g, juce::Rectangle<float> area) const
{
    g.setFont (juce::FontOptions (10.0f));
    for (const int frequency : {50, 100, 200, 500, 1000, 2000, 5000, 10000})
    {
        const float x = getPosition (frequency, 0.0).x;
        g.setColour (findColour (themeGrid));
        g.drawVerticalLine (juce::roundToInt (x), area.getY(), area.getBottom());
        g.setColour (findColour (themeTextDim).withAlpha (0.8f));
        const juce::String text = frequency >= 1000 ? juce::String (frequency / 1000) + "k" : juce::String (frequency);
        g.drawText (text, juce::Rectangle<float> (x + 3.0f, area.getY() + 2.0f, 30.0f, 12.0f), juce::Justification::centredLeft);
    }
    for (double db = range.lowestDb + 12.0; db < range.highestDb; db += 12.0)
    {
        const float y = getPosition (kLowestFrequency, db).y;
        g.setColour (findColour (juce::approximatelyEqual (db, 0.0) ? themeGridStrong : themeGrid));
        g.drawHorizontalLine (juce::roundToInt (y), area.getX(), area.getRight());
        g.setColour (findColour (themeTextDim).withAlpha (0.8f));
        g.drawText ((db > 0.0 ? "+" : "") + juce::String (juce::roundToInt (db)),
                    juce::Rectangle<float> (area.getX() + 4.0f, y - 13.0f, 30.0f, 12.0f), juce::Justification::centredLeft);
    }

    const std::array<std::pair<double, juce::String>, 6> regions{{{60.0, TRANS ("Deep bass")},
                                                                  {250.0, TRANS ("Bass")},
                                                                  {800.0, TRANS ("Low mids")},
                                                                  {2500.0, TRANS ("Mids")},
                                                                  {7000.0, TRANS ("Highs")},
                                                                  {kHighestFrequency, TRANS ("Air")}}};
    float left = area.getX();
    for (const std::pair<double, juce::String>& region : regions)
    {
        const float right = getPosition (region.first, 0.0).x;
        const juce::Rectangle<float> label (left, area.getBottom(), right - left, kLabelHeight);
        g.setColour (findColour (themePanelHeader));
        g.fillRect (label.reduced (1.0f, 0.0f).withTrimmedTop (1.0f));
        g.setColour (findColour (themeTextDim));
        g.drawFittedText (region.second, label.toNearestInt(), juce::Justification::centred, 1, 0.7f);
        left = right;
    }
}

void ResponseDisplay::paint (juce::Graphics& g)
{
    paintFrame (g);
    const juce::Rectangle<float> area = getPlotArea();
    paintGrid (g, area);
    BuiltinProcessor* processor = host.getProcessor();
    if (processor == nullptr)
        return;

    const std::function<double (double)> response = createResponse (*processor);
    juce::Path curve;
    for (float x = area.getX(); x <= area.getRight(); x += 2.0f)
    {
        const double db = juce::jlimit (range.lowestDb - 6.0, range.highestDb + 6.0, response (getFrequencyAt (x)));
        const juce::Point<float> point (x, getPosition (kLowestFrequency, db).y);
        if (juce::approximatelyEqual (x, area.getX()))
        {
            curve.startNewSubPath (point);
        }
        else
        {
            curve.lineTo (point);
        }
    }

    juce::Path fill (curve);
    const float zero = getPosition (kLowestFrequency, 0.0).y;
    fill.lineTo (area.getRight(), zero);
    fill.lineTo (area.getX(), zero);
    fill.closeSubPath();
    {
        const juce::Graphics::ScopedSaveState state (g);
        g.reduceClipRegion (area.toNearestInt());
        g.setColour (findColour (themeAccent).withAlpha (0.18f));
        g.fillPath (fill);
        g.setColour (findColour (themeAccent));
        g.strokePath (curve, juce::PathStrokeType (2.0f));
    }
    paintHandles (g, *processor);
}

void ResponseDisplay::paintHandles (juce::Graphics& g, BuiltinProcessor& processor) const
{
    const bool numbered = getNumHandles() > 1;
    for (int i = 0; i < getNumHandles(); ++i)
    {
        const Handle handle = getHandle (processor, i);
        const juce::Colour colour = getHandleColour (i).withMultipliedAlpha (handle.active ? 1.0f : 0.35f);
        const float radius = kHandleRadius + (i == hovered || i == dragged ? 1.5f : 0.0f);
        const juce::Rectangle<float> circle = juce::Rectangle<float> (radius * 2.0f, radius * 2.0f).withCentre (getHandlePosition (i));
        g.setColour (findColour (themeCanvas));
        g.fillEllipse (circle);
        g.setColour (handle.active ? colour : colour.withMultipliedAlpha (0.4f));
        g.fillEllipse (circle.reduced (handle.active ? 0.0f : 1.5f));
        g.setColour (i == selected && numbered ? findColour (themeText) : colour);
        g.drawEllipse (circle, i == selected && numbered ? 2.0f : 1.2f);
        if (numbered)
        {
            g.setColour (handle.active ? juce::Colours::black.withAlpha (0.8f) : findColour (themeTextDim));
            g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
            g.drawText (juce::String (i + 1), circle, juce::Justification::centred);
        }
    }

    bool anyActive = false;
    for (int i = 0; i < getNumHandles(); ++i)
    {
        anyActive = anyActive || getHandle (processor, i).active;
    }
    if (!anyActive)
    {
        g.setColour (findColour (themeTextDim));
        g.setFont (juce::FontOptions (13.0f));
        g.drawText (TRANS ("Drag a point up to make that area louder, or down to make it quieter"),
                    getPlotArea().withTrimmedTop (getPlotArea().getHeight() * 0.7f), juce::Justification::centredTop);
    }

    const int shown = dragged >= 0 ? dragged : hovered;
    if (shown >= 0 && shown < getNumHandles())
    {
        paintKeyValue (g, juce::Rectangle<float> (20.0f, 20.0f).withCentre (getHandlePosition (shown)).toNearestInt(), getLocalBounds(),
                       getHandle (processor, shown).text, *this);
    }
}
} // namespace syntra
