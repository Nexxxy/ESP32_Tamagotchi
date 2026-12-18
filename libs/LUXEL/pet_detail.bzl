"""Build setting for the detail (fineness) of the pet drawing: --//libs/LUXEL:pet_detail=1..6.

The pets are modelled on a 25x20 grid and rasterized `detail` times finer in each direction
(LUXEL/PetCanvas.h, LUXEL_PET_DETAIL). 1 = the classic coarse look, fastest; 2 = twice as fine; 3 = three
times as fine; 4 to 6 are the very fine pets (canvas up to 150x120, drawn 1:1 with edge smoothing; slowest and
largest: 8 KB for 4, 12.5 KB for 5, 18 KB for 6, three times that in total). The setting applies to the firmware and to the PC programs alike.
"""

PetDetailInfo = provider(doc = "Value of the pet_detail build setting.", fields = ["value"])

def _pet_detail_impl(ctx):
    return PetDetailInfo(value = ctx.build_setting_value)

pet_detail = rule(
    implementation = _pet_detail_impl,
    build_setting = config.string(flag = True),
    doc = "String build setting for the pet detail (1 to 6).",
)
