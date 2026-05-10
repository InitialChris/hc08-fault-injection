import numpy as np
import pandas as pd
import matplotlib.pyplot as plt

def get_rolling_max(data, window_size):
    """
    Extracts the peak envelope using a rolling maximum window.
    Follows the crests of the current spikes.
    """
    s = pd.Series(data)
    rolling_max = s.rolling(window=window_size, center=True).max().bfill().ffill().values
    return rolling_max

def process_rigol_csv(file_path):
    """
    Parses the Rigol CSV format and returns time, voltage, and sample rate.
    """
    with open(file_path, 'r') as file:
        header = file.readline()
    
    header_parts = header.split(',')
    t0 = float(header_parts[1].replace('t0 = ', '').replace('s', '').strip())
    t_inc = float(header_parts[2].replace('tInc = ', '').strip())
    
    sample_rate = 1.0 / t_inc
    
    df = pd.read_csv(file_path, skiprows=1, usecols=[0], names=['voltage'])
    voltage_array = df['voltage'].values
    
    time_array = t0 + np.arange(len(voltage_array)) * t_inc
    
    return time_array, voltage_array, sample_rate

# --- Configuration ---
FILES = {
    'Authentication successful': 'auth_successful.csv',
    'Authentication failed': 'auth_failed.csv',
}

TARGET_CLOCK = 2e6       # Decimation factor
SHUNT_RESISTOR = 22.0    # Ohms
VOLTAGE_OFFSET = 0.2     # Volts added to re-center the baseline

fig, axs = plt.subplots(2, 1, figsize=(10, 6), sharex=True)

# Iterate through the files and plot them on the 2 subplots
for i, (title, file_name) in enumerate(FILES.items()):
    try:
        t_arr, v_raw, s_rate = process_rigol_csv(file_name)
        
        # Apply the calibration offset to the raw voltage
        v_raw_offset = v_raw + VOLTAGE_OFFSET
        
        # Convert voltage to current in milliamperes
        i_raw_ma = (v_raw_offset / SHUNT_RESISTOR) * 1000.0
        
        # Convert time array from seconds to microseconds for better readability
        t_arr_us = t_arr * 1e6
        
        # Calculate dynamic window size
        samples_per_clock = int(s_rate / TARGET_CLOCK)
        window_size = samples_per_clock * 2 
        
        # Calculate the rolling max envelope directly on the current array
        i_rolling_max = get_rolling_max(i_raw_ma, window_size)
        
        # Plot the data
        axs[i].plot(t_arr_us, i_raw_ma, color='lightgray', label='Raw Trace')
        axs[i].plot(t_arr_us, i_rolling_max, color='red', linewidth=1.5, label='Peak Envelope')
        
        # Highlight the control time window (0 to 60 us)
        axs[i].axvspan(0, 60, color='yellow', alpha=0.3)
        
        # Set y-axis minimum to keep the view expanded.
        axs[i].set_ylim(bottom=-0.5)
        
        axs[i].set_title(title, fontweight='bold')
        axs[i].set_ylabel('Current [mA]')
        
        # Simplified legend
        axs[i].legend(loc='upper right')
        
        axs[i].grid(True)
        
    except FileNotFoundError:
        axs[i].text(0.5, 0.5, f"File '{file_name}' not found.", 
                    ha='center', va='center', color='red', transform=axs[i].transAxes)
        axs[i].set_title(title, fontweight='bold')
    except Exception as e:
        print(f"Error processing {file_name}: {e}")

# Set the X-axis label with the new unit
plt.xlabel('Time [µs]')
plt.tight_layout()


plt.show()