# ESP32-C61 (M5Stack CoreMatrix) on pioarduino 55.03.x: the C61 skeleton leaves out -march, add it.
# Remove when the platform is 61.04.00 or later.
Import("env")
flags = ["-march=rv32imac_zicsr_zifencei", "-mabi=ilp32"]
env.Append(CCFLAGS=flags, ASFLAGS=flags, LINKFLAGS=flags)
