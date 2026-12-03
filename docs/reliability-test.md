# Reliability Test

Checks that the `aesd-bmp180` driver gives stable readings over time and handles a lost sensor ([#9](https://github.com/diferrans1/aeld-final-project/issues/9)). The commands run on the board over the serial console, with the image from [hardware-setup.md](hardware-setup.md).

## Serial console
A 3.3 V USB-to-TTL adapter connects to the header: adapter GND to pin 14, TX to pin 10 (RXD), RX to pin 8 (TXD). Its VCC is not connected; the Pi uses its own 2 A or larger supply.

![Serial adapter wiring](images/serial-wiring.png)

On the PC:
```
picocom -b 115200 /dev/ttyUSB0
```

## 1. Stability: 15 minutes of readings
One reading every 5 seconds, 180 readings, logged in the background. Each `cat` starts a new conversion in the driver.
```sh
( i=0; while [ $i -lt 180 ]; do
    if l=$(cat /dev/bmp180 2>&1); then echo "$(date +%s) $l"; else echo "$(date +%s) ERROR $l"; fi
    i=$((i+1)); sleep 5
  done ) > /tmp/bmp180.log &
```
Summary of the log:
```sh
awk '/ERROR/{e++;next}{n++;t=$3;p=$6;st+=t;sp+=p
 if(n==1||t<tl)tl=t; if(t>th)th=t; if(n==1||p<pl)pl=p; if(p>ph)ph=p}
 END{printf "n=%d errors=%d\nT avg %.2f min %.2f max %.2f C\nP avg %.2f min %.2f max %.2f hPa\n",n,e+0,st/n,tl,th,sp/n,pl,ph}' /tmp/bmp180.log
```
Result on our board:
```
n=180 errors=0
T avg 23.19 min 23.10 max 23.40 C
P avg 1012.95 min 1012.75 max 1013.10 hPa
```
All 180 readings succeeded. Over 15 minutes the temperature stayed within 0.3 C and the pressure within 0.35 hPa.

## 2. Reference comparison
Reference readings taken in the same room during the test:

| | Reference | BMP180 (15 minute average) | Difference |
| --- | --- | --- | --- |
| Temperature | 22.9 C (thermometer) | 23.19 C | 0.29 C |
| Pressure | 1014 hPa | 1012.95 hPa | 1.05 hPa |

Both differences are about the size of the sensor's absolute accuracy in the Bosch BMP180 datasheet.

## 3. Sensor disconnect
Read once per second, pull the SDA wire (pin 3) for a few seconds, then plug it back in:
```sh
while true; do cat /dev/bmp180; sleep 1; done
```
Result on our board (shortened):
```
temperature: 24.1 C  pressure: 1012.89 hPa
[ 2383.260712] aesd-bmp180 1-0077: measurement failed: -5
cat: read error: Input/output error
...
[ 2392.355148] aesd-bmp180 1-0077: measurement failed: -5
cat: read error: Input/output error
temperature: 24.5 C  pressure: 1012.86 hPa
temperature: 24.4 C  pressure: 1012.91 hPa
```
While SDA was disconnected, every read failed with `EIO` (`-5`) and the driver logged the error; no wrong values were returned. The readings came back on the first read after reconnecting, with no reboot or module reload. The temperature rose about 1 C while the wires were handled near the sensor.
