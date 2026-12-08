HEADERS := $(wildcard *.h)
SOURCES := $(wildcard *.c)

CFLAGS = -Wall -Wextra -std=c99

build: $(HEADERS) $(SOURCES)
	cc $(SOURCES) $(CFLAGS) -o tau

release: $(HEADERS) $(SOURCES)
	cc $(SOURCES) $(CFLAGS) -o tau -O3 -static

clean:
	rm -f *.o
	rm -f tau
