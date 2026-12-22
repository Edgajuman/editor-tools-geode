#pragma once

#include <algorithm>
#include <cmath>
#include <unordered_map>

namespace picker::studio {
class LayerOpacityModel {
    std::unordered_map<int, float> m_values;
public:
    float get(int layer) const {
        if (layer < 0) return 1.f;
        auto it = m_values.find(layer);
        return it == m_values.end() ? 1.f : it->second;
    }
    bool contains(int layer) const {
        return layer >= 0 && m_values.find(layer) != m_values.end();
    }
    void set(int layer, float value) {
        if (layer < 0 || !std::isfinite(value)) return;
        m_values[layer] = std::clamp(value, 0.f, 1.f);
    }
    bool dimmed() const {
        for (auto const& [layer, value] : m_values)
            if (layer >= 0 && value < .999f) return true;
        return false;
    }
};
}
