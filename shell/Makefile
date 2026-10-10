PKG_CONFIG?=pkg-config

QT_PKGS=Qt6Core Qt6Gui Qt6Qml Qt6Quick
CXXFLAGS+=$(shell $(PKG_CONFIG) --cflags $(QT_PKGS))
LIBS=$(shell $(PKG_CONFIG) --libs $(QT_PKGS))

MOC?=$(shell $(PKG_CONFIG) --variable=libexecdir Qt6Core)/moc

all: pokidee-shell

# Q_OBJECT 때문에 moc가 필요하다.
main.moc: main.cpp
	$(MOC) $< -o $@

main.o: main.cpp main.moc
	$(CXX) -c main.cpp -g -Wall $(CXXFLAGS) -o $@

pokidee-shell: main.o
	$(CXX) $^ -g $(LIBS) -o $@

clean:
	rm -f pokidee-shell main.o main.moc

.PHONY: all clean
