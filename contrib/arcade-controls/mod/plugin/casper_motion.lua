-- Generated from authored motion JSON by compile_motion.py; edit the source data.
-- Existing pose controls only; no game assets or physical support are supplied.
local scratch=buffer.create(4)
local function f(x) buffer.writef32(scratch,0,x);return buffer.readf32(scratch,0) end
local motion={}
motion["entry"]=table.freeze({
    table.freeze({["time"]=f(0.0),["roll"]=f(0.0),["pitch"]=f(0.0),["yaw"]=f(0.0),["lift"]=f(0.0),["hip_drop"]=f(0.0),["hip_back"]=f(0.0),["contact"]=f(0.0),["front_lift"]=f(0.0),["back_lift"]=f(0.0),["front_side"]=f(0.0),["back_side"]=f(0.0),["upper"]=f(0.0),["weight"]=f(1.0)}),
    table.freeze({["time"]=f(0.06),["roll"]=f(0.0),["pitch"]=f(-3.0),["yaw"]=f(0.0),["lift"]=f(0.015),["hip_drop"]=f(0.025),["hip_back"]=f(-0.025),["contact"]=f(0.0),["front_lift"]=f(0.16),["back_lift"]=f(0.14),["front_side"]=f(0.16),["back_side"]=f(0.1),["upper"]=f(0.4),["weight"]=f(1.0)}),
    table.freeze({["time"]=f(0.13),["roll"]=f(90.0),["pitch"]=f(-8.0),["yaw"]=f(0.0),["lift"]=f(0.08),["hip_drop"]=f(0.025),["hip_back"]=f(-0.025),["contact"]=f(0.0),["front_lift"]=f(0.22),["back_lift"]=f(0.2),["front_side"]=f(0.18),["back_side"]=f(0.12),["upper"]=f(0.75),["weight"]=f(1.0)}),
    table.freeze({["time"]=f(0.19),["roll"]=f(180.0),["pitch"]=f(-12.0),["yaw"]=f(0.0),["lift"]=f(0.06),["hip_drop"]=f(0.045),["hip_back"]=f(-0.015),["contact"]=f(1.0),["front_lift"]=f(0.2),["back_lift"]=f(0.17),["front_side"]=f(0.14),["back_side"]=f(0.06),["upper"]=f(1.0),["weight"]=f(1.0)}),
    table.freeze({["time"]=f(0.24),["roll"]=f(180.0),["pitch"]=f(-12.0),["yaw"]=f(0.0),["lift"]=f(0.06),["hip_drop"]=f(0.05),["hip_back"]=f(-0.015),["contact"]=f(1.0),["front_lift"]=f(0.0),["back_lift"]=f(0.08),["front_side"]=f(0.14),["back_side"]=f(0.03),["upper"]=f(1.0),["weight"]=f(1.0)}),
    table.freeze({["time"]=f(0.3),["roll"]=f(180.0),["pitch"]=f(-12.0),["yaw"]=f(0.0),["lift"]=f(0.06),["hip_drop"]=f(0.05),["hip_back"]=f(-0.015),["contact"]=f(1.0),["front_lift"]=f(0.0),["back_lift"]=f(0.0),["front_side"]=f(0.0),["back_side"]=f(0.0),["upper"]=f(1.0),["weight"]=f(1.0)}),
})
motion["flip"]=table.freeze({
    table.freeze({["time"]=f(0.0),["roll"]=f(180.0),["pitch"]=f(-12.0),["yaw"]=f(0.0),["lift"]=f(0.06),["hip_drop"]=f(0.05),["hip_back"]=f(-0.015),["contact"]=f(1.0),["front_lift"]=f(0.0),["back_lift"]=f(0.0),["front_side"]=f(0.0),["back_side"]=f(0.0),["upper"]=f(1.0),["weight"]=f(1.0)}),
    table.freeze({["time"]=f(0.06),["roll"]=f(180.0),["pitch"]=f(-12.0),["yaw"]=f(0.0),["lift"]=f(0.06),["hip_drop"]=f(0.06),["hip_back"]=f(-0.02),["contact"]=f(1.0),["front_lift"]=f(0.0),["back_lift"]=f(0.04),["front_side"]=f(0.14),["back_side"]=f(0.02),["upper"]=f(1.0),["weight"]=f(1.0)}),
    table.freeze({["time"]=f(0.12),["roll"]=f(180.0),["pitch"]=f(-12.0),["yaw"]=f(0.0),["lift"]=f(0.1),["hip_drop"]=f(0.015),["hip_back"]=f(-0.025),["contact"]=f(1.0),["front_lift"]=f(0.2),["back_lift"]=f(0.18),["front_side"]=f(0.16),["back_side"]=f(0.08),["upper"]=f(0.9),["weight"]=f(1.0)}),
    table.freeze({["time"]=f(0.18),["roll"]=f(270.0),["pitch"]=f(-8.0),["yaw"]=f(40.0),["lift"]=f(0.14),["hip_drop"]=f(-0.025),["hip_back"]=f(-0.03),["contact"]=f(0.0),["front_lift"]=f(0.3),["back_lift"]=f(0.28),["front_side"]=f(0.12),["back_side"]=f(0.08),["upper"]=f(0.85),["weight"]=f(1.0)}),
    table.freeze({["time"]=f(0.23),["roll"]=f(330.0),["pitch"]=f(-7.0),["yaw"]=f(90.0),["lift"]=f(0.12),["hip_drop"]=f(-0.035),["hip_back"]=f(-0.035),["contact"]=f(0.0),["front_lift"]=f(0.3),["back_lift"]=f(0.28),["front_side"]=f(0.12),["back_side"]=f(0.08),["upper"]=f(0.8),["weight"]=f(1.0)}),
    table.freeze({["time"]=f(0.31),["roll"]=f(420.0),["pitch"]=f(-5.0),["yaw"]=f(180.0),["lift"]=f(0.1),["hip_drop"]=f(-0.025),["hip_back"]=f(-0.025),["contact"]=f(0.0),["front_lift"]=f(0.3),["back_lift"]=f(0.28),["front_side"]=f(0.12),["back_side"]=f(0.08),["upper"]=f(0.7),["weight"]=f(1.0)}),
    table.freeze({["time"]=f(0.39),["roll"]=f(510.0),["pitch"]=f(0.0),["yaw"]=f(260.0),["lift"]=f(0.07),["hip_drop"]=f(-0.015),["hip_back"]=f(-0.015),["contact"]=f(0.0),["front_lift"]=f(0.25),["back_lift"]=f(0.24),["front_side"]=f(0.1),["back_side"]=f(0.06),["upper"]=f(0.6),["weight"]=f(1.0)}),
    table.freeze({["time"]=f(0.47),["roll"]=f(630.0),["pitch"]=f(0.0),["yaw"]=f(330.0),["lift"]=f(0.05),["hip_drop"]=f(0.0),["hip_back"]=f(-0.005),["contact"]=f(0.0),["front_lift"]=f(0.3),["back_lift"]=f(0.28),["front_side"]=f(0.06),["back_side"]=f(0.04),["upper"]=f(0.4),["weight"]=f(1.0)}),
    table.freeze({["time"]=f(0.54),["roll"]=f(720.0),["pitch"]=f(0.0),["yaw"]=f(360.0),["lift"]=f(0.025),["hip_drop"]=f(0.02),["hip_back"]=f(0.0),["contact"]=f(0.0),["front_lift"]=f(0.15),["back_lift"]=f(0.14),["front_side"]=f(0.02),["back_side"]=f(0.02),["upper"]=f(0.2),["weight"]=f(1.0)}),
    table.freeze({["time"]=f(0.6),["roll"]=f(720.0),["pitch"]=f(0.0),["yaw"]=f(360.0),["lift"]=f(0.0),["hip_drop"]=f(0.0),["hip_back"]=f(0.0),["contact"]=f(0.0),["front_lift"]=f(0.0),["back_lift"]=f(0.0),["front_side"]=f(0.0),["back_side"]=f(0.0),["upper"]=f(0.0),["weight"]=f(0.0)}),
})
motion["hold"]=table.freeze({
    table.freeze({["time"]=f(1.0),["roll"]=f(180.0),["pitch"]=f(-12.0),["yaw"]=f(0.0),["lift"]=f(0.06),["hip_drop"]=f(0.05),["hip_back"]=f(-0.015),["contact"]=f(1.0),["front_lift"]=f(0.0),["back_lift"]=f(0.0),["front_side"]=f(0.0),["back_side"]=f(0.0),["upper"]=f(1.0),["weight"]=f(1.0)}),
})
return table.freeze(motion)
