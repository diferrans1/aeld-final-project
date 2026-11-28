ifeq ($(origin CC),default)
CC = $(CROSS_COMPILE)gcc
endif
CFLAGS ?= -O2 -g
CFLAGS += -Wall -Wextra
LDFLAGS ?=

TARGET = bme280-reader

all: $(TARGET)

$(TARGET): bme280-reader.o bme280.o bmp180.o
	$(CC) $(LDFLAGS) -o $@ $^

test_bme280: test_bme280.o bme280.o
	$(CC) $(LDFLAGS) -o $@ $^

test_bmp180: test_bmp180.o bmp180.o
	$(CC) $(LDFLAGS) -o $@ $^

%.o: %.c bme280.h bmp180.h
	$(CC) $(CFLAGS) -c -o $@ $<

test: test_bme280 test_bmp180
	./test_bme280
	./test_bmp180

clean:
	rm -f *.o $(TARGET) test_bme280 test_bmp180

.PHONY: all test clean
