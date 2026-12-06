#!/usr/bin/env python3
"""Generate an X-macro list of all device interrupts from the CMSIS device
header's IRQn_Type enum.

    python3 tools/gen_vectors.py third_party/cmsis_device_h7/Include/stm32h743xx.h \
        > platform/startup/stm32h743_irq_list.h

startup_stm32h7.c expands the list twice: once to declare a weak handler per
IRQ, once to place each handler at its slot in the vector table.
"""
import re
import sys

hdr_path = sys.argv[1]
hdr = open(hdr_path).read()
enum = hdr[hdr.index("typedef enum"):hdr.index("} IRQn_Type;")]
irqs = [(m.group(1), int(m.group(2)))
        for m in re.finditer(r"^\s+(\w+)_IRQn\s*=\s*(-?\d+)", enum, re.M)]
irqs = [(n, v) for n, v in irqs if v >= 0]  # negative = core exceptions

# A few handler names in ST's startup_*.s differ from the IRQn name.
# Keep ST's names so HAL / CubeMX-generated *_it.c files link unchanged.
ST_HANDLER_NAMES = {"COMP": "COMP1"}


def handler(n):
    return f"{ST_HANDLER_NAMES.get(n, n)}_IRQHandler"


print(f"""/*
 * GENERATED FILE - do not edit by hand.
 * Source: {hdr_path.split('third_party/')[-1]}
 * Tool:   tools/gen_vectors.py
 *
 * X-macro list: IRQ(irq_number_name, handler_function_name)
 * {len(irqs)} interrupts, highest IRQn = {max(v for _, v in irqs)}
 */
#define STM32H743_IRQ_COUNT {max(v for _, v in irqs) + 1}

#define STM32H743_IRQ_LIST(IRQ) \\""")
for n, _ in irqs:
    print(f"    IRQ({n}_IRQn, {handler(n)}) \\")
print("    /* end of list */")
