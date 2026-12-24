#pragma once

#include <algorithm>
#include <cmath>
#include <vector>

// Finds the note of a single guitar string (YIN). No JUCE here, so it can be tested alone.
// It keeps the last 60 ms or so and can be asked at any time. One thread only.
class PitchDetector
{
public:
    struct Result
    {
        double frequency = 0.0;   // 0 when no clear note
        float level = 0.0f;       // RMS
        int midi() const { return frequency > 0.0 ? (int) std::lround(69.0 + 12.0 * std::log2(frequency / 440.0)) : -1; }
    };

    void setSampleRate(double newRate)
    {
        if (newRate == inputRate || newRate <= 0.0)
            return;
        inputRate = newRate;
        step = std::max(1, (int) (inputRate / 22050.0));
        rate = inputRate / step;
        maxLag = (int) (rate / 70.0);
        window = (int) (rate * 0.046);
        reset();
    }

    void reset()
    {
        history.assign((size_t) (window + maxLag + 2), 0.0f);
        sum = 0.0f;
        summed = 0;
    }

    void push(const float* samples, int count)
    {
        // Averaging then keeping one sample in "step" is enough: a guitar has little above 10 kHz.
        incoming.clear();
        for (int i = 0; i < count; ++i)
        {
            sum += samples[i];
            if (++summed == step)
            {
                incoming.push_back(sum / (float) step);
                sum = 0.0f;
                summed = 0;
            }
        }
        const size_t kept = std::min(incoming.size(), history.size());
        std::move(history.begin() + (long long) kept, history.end(), history.begin());
        std::copy(incoming.end() - (long long) kept, incoming.end(), history.end() - (long long) kept);
    }

    Result detect()
    {
        Result result;
        if (history.empty())
            return result;

        double energy = 0.0;
        for (float s : history)
            energy += (double) s * s;
        result.level = (float) std::sqrt(energy / (double) history.size());
        if (result.level < 0.004f)
            return result;

        // The first dip under the threshold is the period. Taking the deepest dip instead
        // would often give two or three periods: the right note, one octave too low.
        std::vector<double>& d = normalised;
        d.assign((size_t) maxLag + 2, 1.0);
        double running = 0.0;
        for (int lag = 1; lag <= maxLag + 1; ++lag)
        {
            double difference = 0.0;
            for (int i = 0; i < window; ++i)
            {
                const double delta = history[(size_t) i] - history[(size_t) (i + lag)];
                difference += delta * delta;
            }
            running += difference;
            d[(size_t) lag] = running > 0.0 ? difference * lag / running : 1.0;
        }

        const int minLag = std::max(2, (int) (rate / 1200.0));
        for (int lag = minLag; lag <= maxLag; ++lag)
        {
            if (d[(size_t) lag] > 0.15)
                continue;
            while (lag < maxLag && d[(size_t) lag + 1] < d[(size_t) lag])
                ++lag;

            const double before = d[(size_t) lag - 1], here = d[(size_t) lag], after = d[(size_t) lag + 1];
            const double curve = before - 2.0 * here + after;
            const double offset = curve > 1.0e-12 ? std::clamp(0.5 * (before - after) / curve, -0.5, 0.5) : 0.0;
            result.frequency = rate / (lag + offset);
            break;
        }
        return result;
    }

private:
    double inputRate = 0.0, rate = 0.0;
    int step = 1, maxLag = 0, window = 0, summed = 0;
    float sum = 0.0f;
    std::vector<float> history, incoming;
    std::vector<double> normalised;
};
