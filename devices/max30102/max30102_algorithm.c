/**
 * @file max30102_algorithm.c
 *
 * @authors MarioS271
 * @copyright AGPLv3 License
 */

#include "max30102_algorithm.h"
#include <math.h>
#include <stdbool.h>

double time_array[BUFFER_SIZE];

#define DEBUG          false
#define MINIMUM_RATIO  0.3

void init_time_array(void)
{
    double time = 0;
    for (int i = 0; i < BUFFER_SIZE; i++) {
        time_array[i] = time;
        time += DELAY_AMOSTRAGEM / 1000.0;
    }
}


void remove_dc_part(int32_t *ir_buffer, int32_t *red_buffer, uint64_t *ir_mean, uint64_t *red_mean)
{
    *ir_mean  = 0;
    *red_mean = 0;
    for (int i = 0; i < BUFFER_SIZE; i++) {
        *ir_mean  += ir_buffer[i];
        *red_mean += red_buffer[i];
    }

    *ir_mean  /= BUFFER_SIZE;
    *red_mean /= BUFFER_SIZE;

    for (int i = 0; i < BUFFER_SIZE; i++) {
        red_buffer[i] = red_buffer[i] - (int32_t)*red_mean;
        ir_buffer[i]  = ir_buffer[i]  - (int32_t)*ir_mean;
    }
}


void remove_trend_line(int32_t *buffer)
{
    double a = 0;
    double b = 0;

    calculate_linear_regression(&a, &b, buffer);

    for (int i = 0; i < BUFFER_SIZE; i++) {
        buffer[i] = (int32_t)((buffer[i] + (-a * time_array[i])) - b);
    }
}


void calculate_linear_regression(double *angular_coef, double *linear_coef, int32_t *data)
{
    int64_t sum_of_y = sum_of_elements(data);

    double sum_of_x = 0;
    for (int i = 0; i < BUFFER_SIZE; i++) {
        sum_of_x += time_array[i];
    }

    double sum_of_x2         = somatoria_x2();
    double sum_of_xy         = sum_of_xy_elements(data);
    double sum_of_x_squared  = sum_of_x * sum_of_x;

    double temp  = sum_of_xy - (sum_of_x * sum_of_y) / BUFFER_SIZE;
    double temp2 = sum_of_x2 - (sum_of_x_squared   / BUFFER_SIZE);

    *angular_coef = temp / temp2;
    *linear_coef  = ((double)sum_of_y / BUFFER_SIZE) - (*angular_coef * (sum_of_x / BUFFER_SIZE));
}


double correlation_datay_datax(int32_t *data_red, int32_t *data_ir)
{
    double sum_of_x = 0;
    double sum_of_y = 0;

    for (int i = 0; i < BUFFER_SIZE; i++) {
        sum_of_x += data_red[i];
        sum_of_y += data_ir[i];
    }

    double x_mean = sum_of_x / BUFFER_SIZE;
    double y_mean = sum_of_y / BUFFER_SIZE;

    double sum_of_x_minus_xmean2 = 0;
    double sum_of_y_minus_ymean2 = 0;
    double covar_xy              = 0;

    for (int i = 0; i < BUFFER_SIZE; i++) {
        sum_of_x_minus_xmean2 += (data_red[i] - x_mean) * (data_red[i] - x_mean);
        sum_of_y_minus_ymean2 += (data_ir[i]  - y_mean) * (data_ir[i]  - y_mean);
        covar_xy              += (data_red[i] - x_mean) * (data_ir[i]  - y_mean);
    }

    double sx = sqrt(sum_of_x_minus_xmean2 / BUFFER_SIZE);
    double sy = sqrt(sum_of_y_minus_ymean2 / BUFFER_SIZE);
    covar_xy /= BUFFER_SIZE;

    return covar_xy / (sx * sy);
}


double spo2_measurement(int32_t *ir_data, int32_t *red_data, uint64_t ir_mean, uint64_t red_mean)
{
    double ir_rms  = rms_value(ir_data);
    double red_rms = rms_value(red_data);

    double Z = (red_rms / (double)red_mean) / (ir_rms / (double)ir_mean);

    return (-45.06 * Z + 30.354) * Z + 94.845;
}


int calculate_heart_rate(int32_t *ir_data, double *r0, double *auto_correlationated_data)
{
    double auto_coorelation_0 = auto_correlation_function(ir_data, 0);
    *r0 = auto_coorelation_0;

    double resultado         = 333;
    double biggest_value     = 0;
    int    biggest_value_index = 0;

    for (int i = 0; i < 125; i++) {
        double auto_correlation_result = auto_correlation_function(ir_data, i);
        double division = auto_correlation_result / auto_coorelation_0;
        auto_correlationated_data[i] = division;

        if (i > 10) {
            if (division > MINIMUM_RATIO) {
                if (biggest_value < division) {
                    biggest_value       = division;
                    biggest_value_index = i;
                    continue;
                }

                resultado = (1.0 / (biggest_value_index * (DELAY_AMOSTRAGEM / 1000.0))) * 60.0;
#if !DEBUG
                return (int)resultado;
#endif
            }
        }
    }
    return (int)resultado;
}


double auto_correlation_function(int32_t *data, int32_t lag)
{
    double soma = 0;
    for (int i = 0; i < (BUFFER_SIZE - lag); i++) {
        soma += (double)data[i] * (double)data[i + lag];
    }
    return soma / BUFFER_SIZE;
}


int64_t sum_of_elements(int32_t *data)
{
    int64_t sum = 0;
    for (int i = 0; i < BUFFER_SIZE; i++) {
        sum += data[i];
    }
    return sum;
}


double sum_of_xy_elements(int32_t *data)
{
    double sum_xy = 0;
    for (int i = 0; i < BUFFER_SIZE; i++) {
        sum_xy += (double)data[i] * time_array[i];
    }
    return sum_xy;
}


double sum_of_squared_elements(int32_t *data)
{
    double sum_squared = 0;
    for (int i = 0; i < BUFFER_SIZE; i++) {
        sum_squared += (double)data[i] * (double)data[i];
    }
    return sum_squared;
}


double somatoria_x2(void)
{
    double resultado = 0;
    for (int i = 0; i < BUFFER_SIZE; i++) {
        resultado += time_array[i] * time_array[i];
    }
    return resultado;
}


double rms_value(int32_t *data)
{
    double somatoria = 0;
    for (int i = 0; i < BUFFER_SIZE; i++) {
        somatoria += (double)data[i] * (double)data[i];
    }
    return sqrt(somatoria / BUFFER_SIZE);
}
