#pragma once

#include <cassert>
#include "../game/planets/planet_screen.hpp"

namespace material_fields_test {
using spectrobes::MaterialFields;
using Field = MaterialFields::Field;
inline void testFields() {
    uint8_t model[128]{};
    model[8] = 32;
    model[24] = model[37] = 1;
    model[42] = 12;
    model[48] = 4;
    model[52] = 32;
    MaterialFields fields(model, sizeof(model));
    assert(fields.set(0, Field::alpha, 31));
    assert(fields.setAll(Field::fog, 1));
    assert(fields.get(0, Field::alpha) == 31 && fields.get(0, Field::fog) == 0x8000);
    assert(!fields.set(1, Field::alpha, 0));
    model[52] = 127;
    assert(!fields.get(0, Field::fog));
}
} // namespace material_fields_test

#ifdef REFERENCE_TEST
extern "C" uint32_t materialFieldRun(uint8_t* data, unsigned size, unsigned op, unsigned index, uint32_t value) {
    using namespace material_fields_test;
    if (op == 23) {
        spectrobes::planet::Screen::Host h;
        if (!spectrobes::planet::bindLandingMaterials(h, data, size)) return 0;
        h.materialAlpha(index, value);
        return 1;
    }
    MaterialFields fields(data, size);
    if (op < 14) return fields.get(index, Field(op)).value_or(0xFFFFFFFF);
    constexpr Field setters[] = {Field::fog, Field::alpha, Field::polygonId, Field::diffuse};
    if (op < 18) return fields.set(index, setters[op - 14], value);
    if (op < 21) return fields.setAll(op == 20 ? Field::diffuse : setters[op - 18], value);
    return fields.changeMask(op == 21 ? MaterialFields::Mask::polygon : MaterialFields::Mask::flags,
                             index != 0, value);
}
#endif
