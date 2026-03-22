CC = gcc
CFLAGS = -Wall -g
LDFLAGS = -lncursesw
TARGET = quotes_app
SRC = main.c

all: $(TARGET)

$(TARGET): $(SRC)
	$(CC) $(CFLAGS) -o $(TARGET) $(SRC) $(LDFLAGS)

clean:
	rm -f $(TARGET)

.PHONY: all clean