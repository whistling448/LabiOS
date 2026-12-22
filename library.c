#include "contracts.h"

static double sine(double angle)
{
    const double half = 1.57079632679489661923;
    const double circle = 4 * half;
    angle -= (int)(angle / circle) * circle;
    if (angle > 2 * half) angle -= circle;
    if (angle < -2 * half) angle += circle;
    if (angle > half) angle = 2 * half - angle;
    if (angle < -half) angle = -2 * half - angle;
    double term = angle, sum = angle;
    for (int index = 2; index <= 18; index += 2) {
        term *= -angle * angle / (index * (index + 1));
        sum += term;
    }
    return sum;
}

float sin_integral(float a, float b, float e)
{
    if (!(e > 0) || a < -1000000 || b > 1000000 || a > b) return 0;
    double length = (double)b - a;
    if (length / e > 10000000) return 0;
    double sum = 0;
    for (int index = 0; index * (double)e < length; ++index) {
        double left = a + index * (double)e;
        double right = a + (index + 1) * (double)e;
        if (right > b) right = b;
#ifdef SECOND
        sum += (sine(left) + sine(right)) * (right - left) / 2;
#else
        sum += sine((left + right) / 2) * (right - left);
#endif
    }
    return (float)sum;
}

float pi(int k)
{
    if (k < 1 || k > 10000000) return 0;
#ifdef SECOND
    double product = 1;
    for (int index = 1; index <= k; ++index) {
        double even = 2.0 * index;
        product *= even * even / (even * even - 1);
    }
    return (float)(2 * product);
#else
    double sum = 0;
    for (int index = 0; index < k; ++index)
        sum += (index % 2 ? -1.0 : 1.0) / (2 * index + 1);
    return (float)(4 * sum);
#endif
}
