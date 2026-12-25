#pragma once

namespace dc {

inline constexpr double kDefaultDelayFallbackSeconds = 3.0;
inline constexpr double kMinDelaySeconds = 0.0;
inline constexpr double kMaxDelaySeconds = 60.0;

double NormalizeDelaySeconds(double seconds);
double GetDefaultDelaySeconds();
void SetDefaultDelaySeconds(double seconds);

}
