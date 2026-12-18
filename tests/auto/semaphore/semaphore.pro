TARGET = tst_semaphore

include(../../common.pri)

HEADERS += ../../../src/engine/semaphore_p.h
SOURCES += \
    tst_semaphore.cpp \
    ../../../src/engine/semaphore_p.cpp
