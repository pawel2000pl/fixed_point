#include "taylormath.h"

namespace taylor {

    const std::size_t max_constant_tab_size = 32;

    std::size_t gamma_tab_size = 0;
    std::uint64_t gamma_tab[max_constant_tab_size];

    std::size_t loop_counter = 0;

    void generate_gamma_tab() {
        gamma_tab_size = 0;
        gamma_tab[gamma_tab_size++] = 1;
        while (gamma_tab_size < max_constant_tab_size) {
            std::uint64_t new_value = gamma_tab[gamma_tab_size-1] * gamma_tab_size;
            if (new_value / gamma_tab_size != gamma_tab[gamma_tab_size-1]) break;
            gamma_tab[gamma_tab_size++] = new_value;
        }
    }


    bool initialize_constants() {
        generate_gamma_tab();
        return 1;
    }


    bool constants_initilized = initialize_constants();


}
