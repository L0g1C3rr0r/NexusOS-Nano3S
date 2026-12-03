# Front LED dashboard controls

Expose the existing authenticated `/api/v1/led` controls from the Nexus miner
dashboard, including RGB color, brightness, off, steady, blink, breathing and
color-cycle effects where supported by the device. The SDK implements these in
`apps/miner/app/mm_led.c` and `apps/miner/miner_mgmt/ctrl/led_fx.c`; command
validation is in `apps/miner/app/ctrl_args.c`. Preserve the existing night-lamp
behavior and the device's fault and status indicators. The first dashboard
settings page implements these commands; its request formatting and response
handling have simulated tests, but it is not yet verified on hardware.
