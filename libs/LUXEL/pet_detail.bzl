"""Build setting for the detail (fineness) of the pet drawing: --//libs/LUXEL:pet_detail=1|2|3.

The pets are modelled on a 25x20 grid and rasterized `detail` times finer in each direction
(LUXEL/PetCanvas.h, LUXEL_PET_DETAIL). 1 = the classic coarse look, fastest; 2 = twice as fine; 3 = three
times as fine (slowest, largest). The setting applies to the firmware and to the PC programs alike.
"""

PetDetailInfo = provider(doc = "Value of the pet_detail build setting.", fields = ["value"])

def _pet_detail_impl(ctx):
    return PetDetailInfo(value = ctx.build_setting_value)

pet_detail = rule(
    implementation = _pet_detail_impl,
    build_setting = config.string(flag = True),
    doc = "String build setting for the pet detail (1, 2 or 3).",
)
