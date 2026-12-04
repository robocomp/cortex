//
// Created by juancarlos on 31/7/20.
//

/*
 * Design note for RT edge covariance support.
 *
 * When RT edge covariance is represented as a full Gaussian on SE(3), the
 * agreed convention is a 6x6 covariance defined on a local se(3)
 * perturbation, ordered as [tx, ty, tz, rx, ry, rz]. The rotational block is
 * expressed as a small-angle perturbation. This convention is intended to be
 * shared by future uncertainty-aware transform APIs so that point, planar
 * pose, and full 6D pose propagation can all use the same edge-level support.
 */

#ifndef DSR_ATTR_NAME_H
#define DSR_ATTR_NAME_H

#include <typeindex>
#include <tuple>
#include <cstdint>
#include <string>
#include <vector>
#include <type_traits>
#include <functional>
#include <unordered_map>
#include <any>
#include <cmath>
#include <memory>
#include <dsr/core/traits.h>
#include <dsr/core/types/crdt_types.h>
#include <dsr/core/types/user_types.h>
#include "type_checker.h"


// Attributes
//Define el tipo utilizado para validar los tipos de atributos durante la compilación
template<const std::string_view& n, AttributeType Tn>
struct Attr {
    static constexpr bool attr_type = std::bool_constant<allowed_types<unwrap_reference_wrapper_t<Tn>>>();
    static constexpr std::string_view attr_name = std::string_view(n);
    static Tn type;
};

template<typename name, class Ta>
static constexpr bool valid_type ()
{
    if constexpr(is_reference_wrapper<decltype(name::type)>::value) {
        using ref_type = typename decltype(name::type)::type;
        using Selected_Type = std::remove_reference_t<std::remove_cv_t<ref_type>>;
        return std::is_same_v<Selected_Type, std::remove_cv_t<std::remove_reference_t<Ta>>>;
    } else {
        using Selected_Type = std::remove_reference_t<std::remove_cv_t<decltype(name::type)>>;
        return std::is_same_v<Selected_Type, std::remove_cv_t<std::remove_reference_t<Ta>>>;
    }
}

template<typename tp>
static constexpr auto reg_fn = []() -> auto
            {
                if constexpr (is_reference_wrapper<tp>::value) {
                    using tp_c = std::remove_const_t<typename tp::type>;
                    return tp_c();
                } else {
                    static_assert(std::is_constructible_v<tp>, "tp is not constructible without arguments, register your type manually");
                    return tp();
                }
            };



#define REGISTER_FN(x, it, stream)  \
                            [[maybe_unused]] inline bool x ##_b =  attribute_types::register_type( x##_str, reg_fn<it>(), stream);     \
                            \


#define REGISTER_TYPE(x, ot, stream) \
                            static constexpr auto    x ##_str = std::string_view(#x ); \
                            using x##_att = Attr< x##_str, ot>;                        \
                            REGISTER_FN(x, ot, stream) \
                            \


#define REGISTER_TYPE_DEPRECATED(x, ot, stream, msg) \
                            static constexpr auto    x ##_str = std::string_view(#x ); \
                            using x##_att [[deprecated(msg)]] = Attr< x##_str, ot>;     \
                            REGISTER_FN(x, ot, stream) \
                            \


#define COMMA_TEMPLATE() ,


inline std::unordered_map<std::string_view, std::function<bool(const std::any&)>> attribute_types::map_fn_;
inline std::vector<std::unique_ptr<std::string>> attribute_types::static_duration_str;

/*
 * Generic
 * */
REGISTER_TYPE(level, int, false)
REGISTER_TYPE(pos_x, float, false)
REGISTER_TYPE(pos_y, float, false)
REGISTER_TYPE(parent, std::uint64_t, false)
// Initial fold state of this node's RT subtree in the graph viewer's "+"/"-" badge. An agent that
// creates a fan of structural children (a floor and its walls) sets it true so they do not flood the
// view. It is a DEFAULT, applied once per node: the badge is the user's from the first click on.
REGISTER_TYPE(collapsed, bool, false)
REGISTER_TYPE(color, std::reference_wrapper<const std::string>, false)
REGISTER_TYPE(texture, std::reference_wrapper<const std::string>, false)
// Legacy dimensions were historically stored as integers, commonly interpreted as millimeters.
// Prefer the metric float attributes width_m / height_m / depth_m in new code.
REGISTER_TYPE_DEPRECATED(width, int, false, "Use width_m_att instead; legacy width_att is deprecated.")
REGISTER_TYPE_DEPRECATED(height, int, false, "Use height_m_att instead; legacy height_att is deprecated.")
REGISTER_TYPE_DEPRECATED(depth, int, false, "Use depth_m_att instead; legacy depth_att is deprecated.")
REGISTER_TYPE(width_m, float, false)  //meters
REGISTER_TYPE(height_m, float, false)
REGISTER_TYPE(depth_m, float, false)
// Per-axis 1-sigma of an object's published box extents, metres, ordered {width_m, depth_m, height_m} (the posterior
// marginal std of the extents the producer publishes). Written by the countable concept agents; read by neighbour
// beliefs as the foreign-box size std (active_inference shared-engine Task S1).
REGISTER_TYPE(size_std_m, std::vector<float>, false)
REGISTER_TYPE(mass, int, false)
REGISTER_TYPE(scalex, int, false)
REGISTER_TYPE(scaley, int, false)
REGISTER_TYPE(scalez, int, false)
REGISTER_TYPE(path, std::reference_wrapper<const std::string>, false)
REGISTER_TYPE(name, std::reference_wrapper<const std::string>, false)
REGISTER_TYPE(active, bool, false)
REGISTER_TYPE(frequency, float, false)  // 


/*
* Edge creation timestamp
*/
REGISTER_TYPE(creation_timestamp, float, true)

/*
 * RT
 * */
REGISTER_TYPE(rt_rotation_euler_xyz, std::reference_wrapper<const std::vector<float>>, true)
REGISTER_TYPE(rt_translation, std::reference_wrapper<const std::vector<float>>, true)
REGISTER_TYPE(rt_quaternion, std::reference_wrapper<const std::vector<float>>, true)
// ── DEPRECATED (2026-09-09), kept until every consumer moves to rt_twist_* below ────────────────
// These two are a bare 3-vector each, overwritten on every publish: no ring slot, no head index and
// NO TIMESTAMP OF THEIR OWN, so a reader cannot tell which pose block a value belongs to, nor that
// it went stale when a producer died. Worse, their layout is ARRAY order in a producer-specific body
// convention ([adv, side, 0] on a robot whose +Y is forward) while rt_translation on the SAME EDGE is
// true axis order — a mismatch that has cost the same 90-degree bug in three separate consumers.
REGISTER_TYPE(rt_translation_velocity, std::reference_wrapper<const std::vector<float>>, true)
REGISTER_TYPE(rt_rotation_euler_xyz_velocity, std::reference_wrapper<const std::vector<float>>, true)
// ── THE TWIST OF THE CHILD FRAME, RING-PACKED IN LOCKSTEP WITH THE POSE ─────────────────────────
// BLOCK_SIZE(3) x HISTORY_SIZE floats each, slotted by the SAME rt_head_index as rt_translation, so
// block i of the twist is the twist AT block i of the pose and carries block i's timestamp.
// ★AXIS ORDER, NOT ARRAY ORDER, AND THAT IS THE WHOLE POINT OF THE NEW NAME.
//   rt_twist_linear  = [vx, vy, vz]  m/s     expressed in the CHILD frame's own axes
//   rt_twist_angular = [wx, wy, wz]  rad/s   expressed in the CHILD frame's own axes
// So a forward-driving robot whose body frame is +Y forward writes its advance rate in SLOT 1, not
// slot 0. A consumer never needs to know that convention: dp = R * v * dt is correct as written,
// which is what lets the extrapolation live in RT_API instead of being re-derived per agent.
REGISTER_TYPE(rt_twist_linear, std::reference_wrapper<const std::vector<float>>, true)
REGISTER_TYPE(rt_twist_angular, std::reference_wrapper<const std::vector<float>>, true)
REGISTER_TYPE(rt_translation_acceleration, std::reference_wrapper<const std::vector<float>>, true)
REGISTER_TYPE(rt_rotation_euler_xyz_acceleration, std::reference_wrapper<const std::vector<float>>, true)
REGISTER_TYPE(rt_timestamps, std::reference_wrapper<const std::vector<uint64_t>> , false)
REGISTER_TYPE(rt_covariance, std::reference_wrapper<const std::vector<float>>, true)
REGISTER_TYPE(rt_covariance_velocity, std::reference_wrapper<const std::vector<float>>, true)
REGISTER_TYPE(rt_covariance_acceleration, std::reference_wrapper<const std::vector<float>>, true)
REGISTER_TYPE(rt_head_index, int, false)
// ── IS THIS EDGE A PARAMETER OR A STATE? ────────────────────────────────────────────────────────
// true  = the transform is a FIXED physical quantity (a sensor mount, a body offset). It has no
//         validity interval, so it is stored as ONE block with NO rt_timestamps, and every
//         timestamped query returns it unchanged. Re-estimating it (self-calibration refining a
//         camera extrinsic) OVERWRITES that block: successive estimates of one constant, where the
//         newest is the best answer for every frame including ones captured earlier.
// absent/false = the transform is a STATE that varies with time, stored as a timestamped ring.
// ★WHY IT IS A STORED ATTRIBUTE AND NOT A CONVENTION. A static edge that acquires timestamps starts
// reporting a clamp on EVERY timestamped query, for ever, growing by one second per second — and it
// poisons every chain it sits in, because a chain reports its worst edge. Measured on this robot:
// one creation-stamped mount produced a 64% Stale share and stale_edges=2 in room_concept's camera
// path. A comment cannot prevent an agent from calling the timestamped overload on such an edge;
// this flag lets RT_API refuse to promote it.
REGISTER_TYPE(rt_static, bool, false)

/*
 * looking-at
 * */
REGISTER_TYPE(looking_at_rotation_euler_xyz, std::reference_wrapper<const std::vector<float>>, true)
REGISTER_TYPE(looking_at_translation, std::reference_wrapper<const std::vector<float>>, true)
REGISTER_TYPE(looking_at_quaternion, std::reference_wrapper<const std::vector<float>>, true)
/*
 * Laser
 * */
REGISTER_TYPE(laser_angles, std::reference_wrapper<const std::vector<float>>, true)
REGISTER_TYPE(laser_dists, std::reference_wrapper<const std::vector<float>>, true)
REGISTER_TYPE(laser_X, std::reference_wrapper<const std::vector<float>>, true)
REGISTER_TYPE(laser_Y, std::reference_wrapper<const std::vector<float>>, true)
REGISTER_TYPE(laser_Z, std::reference_wrapper<const std::vector<float>>, true)
REGISTER_TYPE(laser_R, std::reference_wrapper<const std::vector<u_int8_t>>, true)
REGISTER_TYPE(laser_G, std::reference_wrapper<const std::vector<u_int8_t>>, true)
REGISTER_TYPE(laser_B, std::reference_wrapper<const std::vector<u_int8_t>>, true)
REGISTER_TYPE(laser_D, std::reference_wrapper<const std::vector<float>>, true)
REGISTER_TYPE(laser_intensities, std::reference_wrapper<const std::vector<u_int8_t>>, true)
REGISTER_TYPE(laser_timestamp, uint64_t, false)
REGISTER_TYPE(laser_i, std::reference_wrapper<const std::vector<u_int8_t>>, true)
REGISTER_TYPE(laser_j, std::reference_wrapper<const std::vector<u_int8_t>>, true)

/*
 * Person
 * */
REGISTER_TYPE(person_social_x_pos, std::reference_wrapper<const std::vector<float>>, true)
REGISTER_TYPE(person_social_y_pos, std::reference_wrapper<const std::vector<float>>, true)
REGISTER_TYPE(person_personal_x_pos, std::reference_wrapper<const std::vector<float>>,true )
REGISTER_TYPE(person_personal_y_pos, std::reference_wrapper<const std::vector<float>>,true)
REGISTER_TYPE(person_sharedWidth, std::reference_wrapper<const std::vector<float>>,true)
REGISTER_TYPE(person_intimate_x_pos, std::reference_wrapper<const std::vector<float>>,true)
REGISTER_TYPE(person_intimate_y_pos, std::reference_wrapper<const std::vector<float>>,true)
REGISTER_TYPE(person_id, std::int32_t, false)
REGISTER_TYPE(distance_to_robot, float, false)
REGISTER_TYPE(lambda_cont, std::int32_t, false)
REGISTER_TYPE(is_ready, bool, false)
REGISTER_TYPE(person_name, std::reference_wrapper<const std::string>, false)
REGISTER_TYPE(person_role, std::reference_wrapper<const std::string>, false)
REGISTER_TYPE(person_age, int, false)
REGISTER_TYPE(person_velocity, std::vector<float>, false)
REGISTER_TYPE(velocity_module, float, false)
REGISTER_TYPE(is_followed, bool, false)
REGISTER_TYPE(is_lost, bool, false)
REGISTER_TYPE(person_image, std::reference_wrapper<const std::vector<uint8_t>>, true)
REGISTER_TYPE(person_image_width, int, true)
REGISTER_TYPE(person_image_height, int, true)
REGISTER_TYPE(person_pixel_x, int, true)
REGISTER_TYPE(person_pixel_y, int, true)

/*
 * Personal Space
 * */
REGISTER_TYPE(ps_social_x_pos, std::reference_wrapper<const std::vector<float>>, true)
REGISTER_TYPE(ps_social_y_pos, std::reference_wrapper<const std::vector<float>>, true)
REGISTER_TYPE(ps_personal_x_pos, std::reference_wrapper<const std::vector<float>>,true )
REGISTER_TYPE(ps_personal_y_pos, std::reference_wrapper<const std::vector<float>>,true)
REGISTER_TYPE(ps_intimate_x_pos, std::reference_wrapper<const std::vector<float>>,true)
REGISTER_TYPE(ps_intimate_y_pos, std::reference_wrapper<const std::vector<float>>,true)

/*
 * Object
 * */
REGISTER_TYPE(obj_id, int, false)
REGISTER_TYPE_DEPRECATED(obj_width, int, false, "Use obj_width_m_att instead; legacy obj_width_att is deprecated.")
REGISTER_TYPE_DEPRECATED(obj_height, int, false, "Use obj_height_m_att instead; legacy obj_height_att is deprecated.")
REGISTER_TYPE_DEPRECATED(obj_depth, int, false, "Use obj_depth_m_att instead; legacy obj_depth_att is deprecated.")
REGISTER_TYPE(obj_width_m, float, false)
REGISTER_TYPE(obj_height_m, float, false)
REGISTER_TYPE(obj_depth_m, float, false)
// ── Existence belief, generic across concept agents ──────────────────────────────────────────────
// P(this object is really there), in [0,1]. Cortex already carries per-TYPE detection confidences
// (table_detection_confidence, chair_, cabinet_, door_), but a generic consumer must not reach for a
// type-specific one — it would work for the four types that have it and silently return nothing for
// every other, which reads downstream as "certainly present" rather than "not stated".
// ★ First consumer: room_concept's RGB edge term, which explains away wall samples that an object
// stands in front of. A hard geometric mask there would discard real wall evidence on the strength
// of an object that may not exist, so the occlusion claim is SCALED by this — a marginal detection
// only partly explains away what is behind it, and the term degrades correctly when the belief is
// wrong instead of failing silently.
// ★ ABSENT means "not stated", and a consumer should treat that as 1.0 only where that is the safe
// reading. It is NOT a synonym for zero: an object whose agent has never published a belief is not
// an object believed absent.
REGISTER_TYPE(obj_exist_prob, float, false)   // [0,1]
REGISTER_TYPE(obj_permanence_prob, float, false)   // [0,1] ltom: P(still where it was left), the Beta mean (LTOM spec §13, 2026-11-21)
REGISTER_TYPE(obj_interaction_angle, float, false)
REGISTER_TYPE(obj_interaction_space, float, false)
REGISTER_TYPE(obj_interaction_shape, std::reference_wrapper<const std::string>, false)
REGISTER_TYPE(obj_visible, int, false)
REGISTER_TYPE(projected_bounding_box, std::reference_wrapper<const std::vector<float>>, true)
REGISTER_TYPE(unseen_time, int, false)
REGISTER_TYPE(obj_checked, bool, false)
// Per-frame ROBOT-frame observation of a modelled object (object-anchor z_o): [x,y] or [x,y,yaw],
// plus optional diagonal measurement covariance. Written by concept agents (table/chair/…), read by
// the room localizer to use the object as an SE(2) pose landmark. See common/object_anchor.
REGISTER_TYPE(obj_obs_robot,     std::reference_wrapper<const std::vector<float>>, true)
REGISTER_TYPE(obj_obs_robot_cov, std::reference_wrapper<const std::vector<float>>, true)
REGISTER_TYPE(average_size, std::reference_wrapper<const std::string>, false)
REGISTER_TYPE(is_an_obstacle, bool, false)
REGISTER_TYPE(room_id, uint64_t, false)

/*
 * Object affordances
 * 
 **/
REGISTER_TYPE(aff_x_pos, std::reference_wrapper<const std::vector<float>>, true)
REGISTER_TYPE(aff_y_pos, std::reference_wrapper<const std::vector<float>>, true)
REGISTER_TYPE(aff_interacting, bool, true)


/*
 * camera
 * */
REGISTER_TYPE(cam_rgb, std::reference_wrapper<const std::vector<uint8_t>>, true)
REGISTER_TYPE(cam_depth_focalx, int, false)
REGISTER_TYPE(cam_depth_focaly, int, false)
REGISTER_TYPE(cam_depth_alivetime, uint64_t, false)
REGISTER_TYPE(cam_rgb_cameraID, int, false)
REGISTER_TYPE(cam_rgb_focalx, int, false)
REGISTER_TYPE(cam_rgb_focaly, int, false)
REGISTER_TYPE(cam_rgb_alivetime, uint64_t, true)
REGISTER_TYPE(cam_rgb_width, int, false)
REGISTER_TYPE(cam_rgb_height, int, false)
REGISTER_TYPE(cam_rgb_depth, int, true)
REGISTER_TYPE(cam_depth, std::reference_wrapper<const std::vector<uint8_t>>, true)
REGISTER_TYPE(cam_depth_cameraID, int, false)
REGISTER_TYPE(cam_depthFactor, float, false)
REGISTER_TYPE(cam_depth_height, int, false)
REGISTER_TYPE(cam_depth_width, int, false)

/*
 * Robot
 * */

REGISTER_TYPE(viriato_head_pan_tilt_nose_pos_ref, std::reference_wrapper<const std::vector<float>>, true)
REGISTER_TYPE(viriato_head_pan_tilt_nose_speed_ref, std::reference_wrapper<const std::vector<float>>, true)

REGISTER_TYPE(robot_current_advance_speed, float, true) // robot frame m/s
REGISTER_TYPE(robot_current_angular_speed, float, true)     // robot frame rad/s
REGISTER_TYPE(robot_current_side_speed, float, true)    // robot frame m/s
REGISTER_TYPE(robot_current_speed_timestamp, uint64_t, true)  // wall clock, epoch ms
// Simulation clock, ms since world load, for the sample robot_current_*_speed came from; 0 when
// robot_current_speed_simulated is false. A simulator's velocities are per SIMULATION second, so
// anything integrating them (a high-rate propagation between optimized poses, say) must integrate
// over THIS clock or it over-counts by the sim/wall ratio. The wall stamp above stays authoritative
// for latency and staleness, in simulation too.
REGISTER_TYPE(robot_current_speed_sim_timestamp, uint64_t, true)
REGISTER_TYPE(robot_current_speed_simulated, bool, true)

// Per-sample VARIANCE of the three velocities above, as the PRODUCER states it, in the ROBOT frame:
// [var_adv, var_side, var_rot], units (m/s)^2, (m/s)^2, (rad/s)^2. Forwarded from the FullPoseEuler
// velCov block, which already carries exactly this and was previously dropped at the graph boundary.
//
// ROBOT FRAME IS NOT A CHOICE HERE. The producer is a base driver with no notion of a room or a
// world, so a body-frame variance is the only thing it can state. A consumer that needs it in the
// world frame must rotate it itself, with the heading AND the heading's own uncertainty -- which is
// exactly the conflation keeping it body-frame avoids.
//
// ⚠ THIS IS A PER-SAMPLE VARIANCE, NOT A NOISE DENSITY. A consumer wanting a density (sigma^2 per
// second, so the variance over an interval T is sigma^2*T) multiplies by the SAMPLING INTERVAL:
// sigma = sqrt(var_sample * dt_sample). Handing a raw per-sample variance to a preintegrator
// over-states the noise by dt_sample/dt whenever a segment spans several samples. The two stamps
// above make dt_sample exactly knowable, which is why this attribute is worth having rather than a
// config constant.
//
// A NEGATIVE entry means "the producer does not know" for THAT channel, matching the FullPoseEuler
// convention (m00 = -1) and ImuFrame's gyro_var/acc_var. The attribute is ABSENT ENTIRELY when the
// producer states nothing at all, so "never published" and "published as unknown" stay distinct --
// a zero would read downstream as infinite confidence, which is the failure this guards.
//
// ★ A consumer must treat this as something that can only LOOSEN its own model: the model constants
// it is combined with are lumped MODEL error (slip, timing, unmodelled dynamics), a different
// quantity from sensor noise, so the two add in quadrature rather than one replacing the other.
REGISTER_TYPE(robot_current_speed_variance, std::reference_wrapper<const std::vector<float>>, true)

// ── Ground truth, SIMULATION ONLY ────────────────────────────────────────────────────────────────
// The robot's TRUE pose, straight off the Webots supervisor node, for testing and validation only.
// A localiser cannot be graded against its own residual -- a wrong pose fitted well scores as well
// as a right one (measured 2026-08-22: SDF 0.009 with the yaw 0.35 rad out) -- so validation needs
// a witness from outside the estimator. This is it.
// ⚠ WRITTEN ONLY WHEN THE PRODUCER SAYS simulated==true. On real hardware these attributes are
// simply ABSENT, so a consumer that reads them gets nothing rather than something plausible and
// wrong. Absence is the gate; there is no flag to misconfigure. NEVER feed these to an estimator.
// Can the base command an INSTANTANEOUS lateral velocity in its own frame? A mecanum/omni
// base can; a differential one cannot, and for it robot_current_side_speed is identically 0.
// Declared per robot in robot_concept's config and published here, because no consumer can
// tell from the graph otherwise: the controller issues setSpeedBase(side, adv, rot)
// unconditionally and room_concept's odometry carries a dx_local = side*dt term, so on a
// differential base both are describing motion the robot cannot make. ABSENT means unknown —
// keep whatever you do today; it is not a licence to assume either value.
REGISTER_TYPE(robot_holonomic, bool, false)

// ── BASE CAPABILITY AND GEOMETRY, from the base component's own config ───────────────────────
// These are what the HARDWARE can do, not what any agent chooses to do. Keep that distinction:
// a controller's MaxAdvSpeed/MaxRotSpeed are a POLICY (how fast we drive), and merging the two
// is what let room_concept's pose clamp bound real motion by a comfort preference. A consumer
// should assert its policy <= these, never substitute one for the other.
// Source of truth is SVD48VBase's etc/config_*.toml — the same file on the real robot — read by
// robot_concept via Agent.base_config_file. SI units here; that file is in mm and mm/s.
REGISTER_TYPE(robot_max_linear_speed, float, false)   // m/s   (bounds x AND lateral on an omni base)
REGISTER_TYPE(robot_max_rot_speed, float, false)      // rad/s
REGISTER_TYPE(robot_max_linear_accel, float, false)   // m/s^2
REGISTER_TYPE(robot_max_linear_decel, float, false)   // m/s^2
REGISTER_TYPE(robot_wheel_radius, float, false)       // m
REGISTER_TYPE(robot_axes_length, float, false)        // m, track width between drive wheels
REGISTER_TYPE(robot_wheel_base, float, false)         // m, longitudinal distance between axles (distAxes; omni base only)
// The base's DEADBAND (registered 2026-10-20, local-motion policy Task 7): the smallest |v| / |w| the base actually
// executes. MEASURED (controller/tools/measure_deadband.py), not in SVD48VBase's file, so robot_concept publishes it
// from its own config (Agent.base_min_linear_speed / base_min_rot_speed). ABSENT = unknown, never 0.
REGISTER_TYPE(robot_min_linear_speed, float, false)   // m/s
REGISTER_TYPE(robot_min_rot_speed, float, false)      // rad/s

// ── THE LEARNT BODY: room_concept's online motion calibrator, on the robot node ─────────────────────
// CORRECTIONS RELATIVE TO the nominal body above (robot_concept's, from shadow.json), never replacements
// for it: k_v = +0.01 means the wheels report 1% too far. Fractional scales, eps_yaw in rad, b_omega in
// rad/s (physical sign: the gyro reads omega + b). The vectors are in the order of body_calib_names
// (comma-separated), so a consumer reads by name and the estimator may append parameters.
// Written by room_concept whenever the estimator re-solves; not streamed. Nothing writes them back to
// shadow.json -- that is a separate, deliberate step.
REGISTER_TYPE(body_calib_names, std::string, false)
REGISTER_TYPE(body_calib_values, std::reference_wrapper<const std::vector<float>>, false)
REGISTER_TYPE(body_calib_sigmas, std::reference_wrapper<const std::vector<float>>, false)   // posterior sd
REGISTER_TYPE(body_calib_informed, int, false)   // bitmask, bit i: the data has shrunk parameter i's sd
REGISTER_TYPE(body_calib_applied, int, false)    // bitmask, bit i: parameter i is correcting the odometry
REGISTER_TYPE(body_calib_episodes, int, false)   // motion episodes behind the estimate
REGISTER_TYPE(body_calib_timestamp, uint64_t, false)   // ms, the localiser cycle of the last re-solve

REGISTER_TYPE(robot_gt_x, float, true)      // world frame, metres
REGISTER_TYPE(robot_gt_y, float, true)      // world frame, metres
REGISTER_TYPE(robot_gt_angle, float, true)  // world frame yaw, radians
REGISTER_TYPE(robot_gt_timestamp, uint64_t, true)

REGISTER_TYPE(robot_local_linear_velocity, std::reference_wrapper<const std::vector<float>>, true)
REGISTER_TYPE(robot_local_angular_velocity, std::reference_wrapper<const std::vector<float>>, true)
REGISTER_TYPE(robot_ref_adv_speed, float, true) // robot frame m/s
REGISTER_TYPE(robot_ref_rot_speed, float, true) // robot frame rad/s
REGISTER_TYPE(robot_ref_side_speed, float, true) // robot frame m/s
REGISTER_TYPE(robot_ref_speed_timestamp, uint64_t, true) //ms
REGISTER_TYPE(robot_target_x, float, true) 
REGISTER_TYPE(robot_target_angle, float, true)
REGISTER_TYPE(robot_occupied, bool, false)
/*
 * Arm
 * */
REGISTER_TYPE(viriato_arm_tip_target, std::reference_wrapper<const std::vector<float>>,  false)

/*
 * Plan
 * */
REGISTER_TYPE(plan, std::reference_wrapper<const std::string>, false)
REGISTER_TYPE(plan_target_node_id, int, false)

/*
 * Mind
 * */
REGISTER_TYPE(current_intention, std::reference_wrapper<const std::string>, false)
REGISTER_TYPE(grid_as_string, std::reference_wrapper<const std::string>, false)
REGISTER_TYPE(arrival_time, float, false)


/*
 * World
 * */
REGISTER_TYPE(OuterRegionLeft, int, false)
REGISTER_TYPE(OuterRegionRight, int, false)
REGISTER_TYPE(OuterRegionBottom, int, false)
REGISTER_TYPE(OuterRegionTop, int, false)
// ── Which SCENARIO the robot is in ───────────────────────────────────────────────────────────────
// A robot is not a place. The same P3Bot runs in the WAF room and in the apartment, and the same
// apartment hosts P3Bot and Shadow — so ROBOT identity (which mount, which noise floor) and SCENARIO
// identity (which floor plan, which ceiling height) are independent, and a config keyed on one
// cannot express the other. Published by robot_concept, which is the component that exists in both
// simulation and reality; the bridge knows the world too but only in simulation.
// Consumed by room_concept to select its layout, and available to anything else that needs to know
// where it is rather than what it is.
REGISTER_TYPE(scenario_name, std::reference_wrapper<const std::string>, false)

REGISTER_TYPE(world_outline_x, std::reference_wrapper<const std::vector<float>>, false)
REGISTER_TYPE(world_outline_y, std::reference_wrapper<const std::vector<float>>, false)

/*
 * Path to target
 * */
REGISTER_TYPE(path_x_values, std::reference_wrapper<const std::vector<float>>, false)
REGISTER_TYPE(path_y_values, std::reference_wrapper<const std::vector<float>>, false)
REGISTER_TYPE(path_target_x, float, false)
REGISTER_TYPE(path_target_y, float, false)
REGISTER_TYPE(path_is_cyclic, bool, false)

/*
 * Battery
 * */
REGISTER_TYPE(battery_load, float, false);
REGISTER_TYPE(battery_V, float, false);
REGISTER_TYPE(battery_A, float, false);
REGISTER_TYPE(battery_P, float, false);
REGISTER_TYPE(battery_CE, float, false);
REGISTER_TYPE(battery_TTG, float, false);

/*
 * Wifi signal
 * */
REGISTER_TYPE(wifi_signal, int, false);

/*
 * Ultrasound belt
 * */
REGISTER_TYPE(ultrasound_dists, std::reference_wrapper<const std::vector<float>>, false);
REGISTER_TYPE(ultrasound_x_pos, std::reference_wrapper<const std::vector<float>>, false);
REGISTER_TYPE(ultrasound_y_pos, std::reference_wrapper<const std::vector<float>>, false);

/*
 * Room
 * */
REGISTER_TYPE(delimiting_polygon_x, std::reference_wrapper<const std::vector<float>>, false);
REGISTER_TYPE(delimiting_polygon_y, std::reference_wrapper<const std::vector<float>>, false);
// PER-EDGE uncertainty of delimiting_polygon_x/y, 3 floats per edge, in polygon edge order
// (edge i joins vertex i to vertex (i+1) mod N, so the vector has 3·N entries):
//   [σ_off², cov(off, φ), σ_φ²]  — offset in m² along the edge's normal, cross term in m·rad, direction in rad²,
// expressed at the edge's MIDPOINT (so offset and direction are as decorrelated as the data allow).
// A reader that finds it absent, or with size ≠ 3·N, must fall back to its own default.
REGISTER_TYPE(delimiting_polygon_cov, std::reference_wrapper<const std::vector<float>>, false);
REGISTER_TYPE(room_height, float, false);
/* The ceiling height's own uncertainty, metres, beside the value it qualifies. Written by
 * room_concept from the LiDAR's ceiling plane; it is the PLANE'S SPREAD and not a standard error,
 * because the histogram behind it is leaky and its count is the same ceiling seen again on every
 * scan (LidarIngestor::update_ceiling_cap says so at the point of measurement).
 * ★ It exists so the height can be RE-MEASURED rather than only displayed. A camera's mount fit
 *   reads the ceiling directly -- solve the mount from floor corners alone and from ceiling corners
 *   alone and the two differ by exactly the ceiling's error -- so a camera can refine this number,
 *   and a refinement needs a prior WITH A WIDTH. A value alone cannot say how far it may move.
 * ⚠ 0 means never measured, which is not the same as "measured and perfectly known". */
REGISTER_TYPE(room_height_sigma, float, false);
REGISTER_TYPE(room_is_oriented, bool, false);
/* P(this room is explored), registered 2026-10-21 (active_inference local-policy plan, Task 5). Written by
 * room_concept on the room node: a BELIEF, not a coverage threshold -- from the boundary actually seen and the
 * expected information still left in its afford_room vs that offer's time cost. An LTSM-recalled room starts
 * from what memory restored. Read by the controller's mission predicate `until explored(room)`.
 * ABSENT means never assessed, not "unexplored". */
REGISTER_TYPE(room_explored_p, float, false);   // [0,1]
REGISTER_TYPE(center_x, float, false);
REGISTER_TYPE(center_y, float, false);
REGISTER_TYPE(corner1, std::reference_wrapper<const std::vector<float>>, false);
REGISTER_TYPE(corner2, std::reference_wrapper<const std::vector<float>>, false);
REGISTER_TYPE(corner3, std::reference_wrapper<const std::vector<float>>, false);
REGISTER_TYPE(corner4, std::reference_wrapper<const std::vector<float>>, false);

/*
*meshes
*/
REGISTER_TYPE(mesh_vertices, std::reference_wrapper<const std::vector<float>>, false)


/* * * * * * * * * * *
 * MELEX-RODAO ATTR  *
 * * * * * * * * * * */


/*
 * Road
 * */

REGISTER_TYPE(road_name, std::reference_wrapper<const std::string>, false)

/*
 * Building
 * */

REGISTER_TYPE(building_name, std::reference_wrapper<const std::string>, false)

/*
 * Vehicle
 * */

REGISTER_TYPE(vehicle_id, int, false)
REGISTER_TYPE(vehicle_occupancy, bool, false)
REGISTER_TYPE(vehicle_throttle, float, false)
REGISTER_TYPE(vehicle_steer, float, false)
REGISTER_TYPE(vehicle_brake, float, false)
REGISTER_TYPE(vehicle_gear, int, false)
REGISTER_TYPE(vehicle_manual_gear, bool, false)
REGISTER_TYPE(vehicle_handbrake, bool, false)
REGISTER_TYPE(vehicle_reverse, bool, false)

/*
 * Camera
 * */
REGISTER_TYPE(cam_id, int, false)
REGISTER_TYPE(cam_name, std::reference_wrapper<const std::string>, false)
REGISTER_TYPE(cam_image, std::reference_wrapper<const std::vector<uint8_t>>, true)
REGISTER_TYPE(cam_width, int, false)
REGISTER_TYPE(cam_height, int, false)
REGISTER_TYPE(cam_is_on, bool, false)
REGISTER_TYPE(cam_time_stamp, float, false)
REGISTER_TYPE(cam_sensor_tick, float, false)
REGISTER_TYPE(cam_fov, float, false)
// Equirectangular (360) intrinsics: panorama column convention (mirror sign ±1, seam zero offset).
REGISTER_TYPE(cam_equirect_azimuth_sign, float, false)
REGISTER_TYPE(cam_equirect_azimuth_offset, float, false)
REGISTER_TYPE(mask_azimuth_windows, std::reference_wrapper<const std::vector<float>>, false)  // masks_ricoh: [from,to] x K camera-frame azimuth intervals (rad, CCW) of the strips the detector ran on this frame; absent/empty = unknown
// 360-panorama projection model: "equirectangular" (spherical, elevation∝angle) or "cylindrical" (webots
// camera: azimuth linear, ELEVATION planar ∝ tan). Selects CameraAPI's vertical map; azimuth is common.
REGISTER_TYPE(cam_projection, std::reference_wrapper<const std::string>, false)

/*
 * GPS
 * */
REGISTER_TYPE(gps_id, int, false)
REGISTER_TYPE(gps_latitude, float, false)
REGISTER_TYPE(gps_longitude, float, false)
REGISTER_TYPE(gps_altitude, float, false)
REGISTER_TYPE(gps_time_stamp, float, false)
REGISTER_TYPE(gps_sensor_tick, float, false)
REGISTER_TYPE(gps_map_x, float, false)
REGISTER_TYPE(gps_map_y, float, false)
REGISTER_TYPE(gps_azimut, float, false)
REGISTER_TYPE(gps_rot, float, false)
REGISTER_TYPE(gps_UTMx, float, false)
REGISTER_TYPE(gps_UTMy, float, false)

/*
 * IMU
 * */

REGISTER_TYPE(imu_id, int, false)
REGISTER_TYPE(imu_accelerometer, std::reference_wrapper<const std::vector<float>>, false)
REGISTER_TYPE(imu_gyroscope, std::reference_wrapper<const std::vector<float>>, false)
REGISTER_TYPE(imu_compass, float, false)
REGISTER_TYPE(imu_time_stamp, uint64_t, false)                // wall clock, epoch ms
// Simulation clock, ms since world load, for the sample the imu_* attributes above came from; 0 when
// imu_simulated is false. A simulated gyro reports rad per SIMULATION second, so a consumer
// integrating it must integrate over THIS clock or it over-counts by however far the sim is running
// behind real time. imu_time_stamp stays authoritative for latency and staleness.
REGISTER_TYPE(imu_sim_time_stamp, uint64_t, false)
REGISTER_TYPE(imu_simulated, bool, false)
REGISTER_TYPE(imu_sensor_tick, uint64_t, false)

REGISTER_TYPE(imu_linear_pose, std::reference_wrapper<const std::vector<float>>, false)
REGISTER_TYPE(imu_angular_euler_xyz_pose, std::reference_wrapper<const std::vector<float>>, false)
REGISTER_TYPE(imu_angular_quaternion_pose, std::reference_wrapper<const std::vector<float>>, false)
REGISTER_TYPE(imu_linear_velocity, std::reference_wrapper<const std::vector<float>>, false)
REGISTER_TYPE(imu_angular_velocity, std::reference_wrapper<const std::vector<float>>, false)
REGISTER_TYPE(imu_linear_acceleration, std::reference_wrapper<const std::vector<float>>, false)
REGISTER_TYPE(imu_angular_acceleration, std::reference_wrapper<const std::vector<float>>, false)



/*
 * SERVO
 * */

REGISTER_TYPE(servo_ref_pos, float, false)
REGISTER_TYPE(servo_ref_speed, float, false)
REGISTER_TYPE(servo_pos, float, false)
REGISTER_TYPE(servo_speed, float, false)
REGISTER_TYPE(servo_moving, bool, false)
	
/*
 * Agents
 * */
REGISTER_TYPE(timestamp_agent, uint64_t, false)
REGISTER_TYPE(timestamp_creation, uint64_t, false)
REGISTER_TYPE(timestamp_alivetime, uint64_t, false)
REGISTER_TYPE(agent_id, uint32_t , false)
REGISTER_TYPE(agent_name, std::reference_wrapper<const std::string>, false)
REGISTER_TYPE(active_agent, bool, false)
REGISTER_TYPE(cpu_usage, float, false)
REGISTER_TYPE(memory_usage, uint32_t , false)
REGISTER_TYPE(num_procs, uint32_t, false)
REGISTER_TYPE(agent_description, std::reference_wrapper<const std::string>, false)
// Deployment metadata, self-reported once at agent-node creation (see AgentInfoAPI). Feeds the
// "mind" node network view: agent_cmd/agent_cwd are the launch command + working dir read from
// /proc/self, agent_config is the raw contents of the etc/config passed on the command line.
REGISTER_TYPE(agent_cmd, std::reference_wrapper<const std::string>, false)
REGISTER_TYPE(agent_cwd, std::reference_wrapper<const std::string>, false)
REGISTER_TYPE(agent_config, std::reference_wrapper<const std::string>, false)
// Process id of the agent (getpid). Lets the mind network view attribute each loopback TCP
// connection to the exact client agent (inode→pid→agent), i.e. per-connection bandwidth.
REGISTER_TYPE(agent_pid, std::uint32_t, false)
// Live health of the agent, self-reported on every state transition (see rc::AgentStatePublisher).
// Two independent axes: the generated GRAFCET/QStateMachine step the agent is executing, and the
// agent-presence lifecycle (are its required peers there?). They are NOT redundant: an agent parked
// in on_waiting_loop waiting for peers still reports FSM "Compute". The publisher also derives a
// worst-wins `color` from the pair so any graph viewer paints the agent node without duplicating
// the mapping.
REGISTER_TYPE(agent_fsm_state, std::string, false)      /* Initialize | Compute | Emergency | Restore */
REGISTER_TYPE(agent_presence_state, std::string, false) /* Waiting | Operating | Degraded */
// Live media-plane throughput (bytes/s) the producer (SensorMediaPublisher) writes onto a sensor's
// descriptor node. The heavy frames travel over zero-copy DDS shared memory, invisible to packet
// capture, so this self-reported figure is the only way the mind view can show real media bandwidth.
REGISTER_TYPE(media_bps, float, false)


/*
* WAYP
* */
REGISTER_TYPE(wayp_id, int, false)
REGISTER_TYPE(wayp_x, int, false)
REGISTER_TYPE(wayp_y, int, false)
REGISTER_TYPE(wayp_time_stamp, float, false)
REGISTER_TYPE(wayp_sensor_tick, float, false)

/*
* TASK
* */
REGISTER_TYPE(task_id, int, false)
REGISTER_TYPE(task_assigned, bool, false)
REGISTER_TYPE(task_car, int, false)
REGISTER_TYPE(task_completed, bool, true)
REGISTER_TYPE(task_creation, uint64_t, false)
REGISTER_TYPE(task_movement, bool, false)
REGISTER_TYPE(task_pickup_values, std::reference_wrapper<const std::vector<float>>, false)
REGISTER_TYPE(task_destination_values, std::reference_wrapper<const std::vector<float>>, false)
REGISTER_TYPE(task_time_stamp, float, false)
REGISTER_TYPE(task_sensor_tick, float, false)

/*
* ROOM
* */
REGISTER_TYPE(corner_id, int, false)
REGISTER_TYPE(valid, bool, false)

/*
* DOOR
* */
REGISTER_TYPE(other_side_door_name, std::reference_wrapper<const std::string>, false)
REGISTER_TYPE(connected_room_name, std::reference_wrapper<const std::string>, false)

/*
* INTENTION EDGE
* */
/* agent_id and valid are already defined */
REGISTER_TYPE(state, std::string, false) /* State of the intention edge { waiting, in_progress, aborted, failed, completed} */
REGISTER_TYPE(offset_xyz, std::reference_wrapper<const std::vector<float>>, false)  /* 3-vector Offset for the edge */
REGISTER_TYPE(orientation, std::reference_wrapper<const std::vector<float>>, false) /* 3-vector Orientation for the offset */
REGISTER_TYPE(tolerance, std::reference_wrapper<const std::vector<float>>, false)  /* 6-vector Tolerance for the offset and orientation*/
REGISTER_TYPE(subsystem, std::string, false) /* Subsystem that will execute the intention {base, arm_0, head}*/
REGISTER_TYPE(bt_state, std::string, false) /* Subsystem that will execute the intention {base, arm_0, head}*/


/* TESTS
 * */

typedef std::array<float, 2> vec2;
typedef std::array<float, 3> vec3;
typedef std::array<float, 4> vec4;
typedef std::array<float, 6> vec6;


REGISTER_TYPE(test_string_type, std::string, false)
REGISTER_TYPE(test_double_type, double, false)
REGISTER_TYPE(test_uint32_type, uint32_t , false)
REGISTER_TYPE(test_uint64_vec_type, std::reference_wrapper<const std::vector<uint64_t>> , false)
REGISTER_TYPE(test_vec2_type, std::reference_wrapper<const vec2> , false)
REGISTER_TYPE(test_vec3_type, std::reference_wrapper<const vec3> , false)
REGISTER_TYPE(test_vec4_type, std::reference_wrapper<const vec4> , false)
REGISTER_TYPE(test_vec6_type, std::reference_wrapper<const vec6> , false)

/*
*COMPRESSED
*/
REGISTER_TYPE(compresssed_id, int, false)
REGISTER_TYPE(compressed_data, std::reference_wrapper<const std::vector<uint8_t>>, false)

// NEW ATTRIBUTES FOR ACTIVE INFERENCE AGENTS
// ── table-concept sensing interface (written by robot_concept, read by table-concept) ───────────
REGISTER_TYPE(candidate_pts,       std::reference_wrapper<const std::vector<float>>, false)
REGISTER_TYPE(residual_pts,        std::reference_wrapper<const std::vector<float>>, false)
REGISTER_TYPE(residual_mass,       int,                                               false)
REGISTER_TYPE(explanation_ratio,   float,                                             false)
REGISTER_TYPE(last_sensing_frame,  int,                                               false)
// REMOVED 2026-08-14: rfe_pts. bottle_concept's copy of the *_voxel_bank_pts dead write — the accumulated
//   mask-support bank, up to 4000 points x 3 floats per publish, with no reader anywhere in the tree and
//   (unlike its five siblings) no gate either. Writer removed in active_inference.

// ── residual_concept occupancy-GRID costmap (written by residual_concept on the `grid` node; occupied +
//    inflated-border cell centres for display; encoded obstacle hulls for the controller's planner) ──────
REGISTER_TYPE(grid_occupied_cells, std::reference_wrapper<const std::vector<float>>, false)  // [x,y,z]×N occupied
// Added 2026-08-23 for the residual COLUMN display: the band BOTTOM of each occupied cell, one float per
// entry of grid_occupied_cells and in the SAME order (grid_occupied_cells carries only the TOP). Without
// it every residual column has to be drawn standing on the floor, which claims the volume under a table
// is blocked when the evidence is an unknown object ON the table. Source: OccupancyGrid::readout_zband().
REGISTER_TYPE(grid_occupied_zlow,  std::reference_wrapper<const std::vector<float>>, false)  // [zlow]×N, pairs with ↑
REGISTER_TYPE(grid_border_cells,   std::reference_wrapper<const std::vector<float>>, false)  // [x,y,z]×N inflated ring
REGISTER_TYPE(grid_obstacle_hulls, std::reference_wrapper<const std::vector<float>>, false)  // [P,(V,x,y…)×P] footprints
REGISTER_TYPE(grid_cell_size,      float,                                            false)  // cell edge (m)
// ── Beta–Bernoulli BELIEF FIELD (dense, row-major over the grid extent) — the planner plans over belief:
//    grid_occupancy_prob = mean occupancy P (collision RISK); grid_occupancy_var = Var[P] (EPISTEMIC term).
//    grid_field_meta = [xmin, ymin, cell_size, width, height] to interpret the row-major arrays. Cells EXPLAINED
//    by a modelled object are collapsed to (P=0, Var=0) at publish (the object agent owns that region). ──
REGISTER_TYPE(grid_occupancy_prob, std::reference_wrapper<const std::vector<float>>, false)  // dense P, row-major
REGISTER_TYPE(grid_occupancy_var,  std::reference_wrapper<const std::vector<float>>, false)  // dense Var[P], row-major
REGISTER_TYPE(grid_field_meta,     std::reference_wrapper<const std::vector<float>>, false)  // [xmin,ymin,cell,w,h]


// ── REMOVED 2026-08-14: the four *_voxel_bank_pts registrations (table_/chair_/door_/cabinet_).
//    They were never voxels — the points are the 3-D support of a segmentation mask, split by the
//    owning model's own SDF. Six agents wrote up to 4000 points x 3 floats per object per publish into
//    the CRDT graph and NOTHING in the whole components tree read them (audited 2026-08-14). The
//    accumulated bank stays, in-process, where the round-vs-square shape decision reads it.

// ── table-concept active-perception ROI channel (written by table_concept) ─────────────────────
//    Registered 2026-07-21 so table_scene_graph.cpp can use the TYPE-ATTRIBUTED setters instead of the
//    runtime_checked_* string form (see CLAUDE.md). table_roi_offset is an [ox,oy]-packed float
//    array; the ROI + detection scalars drive the controller's lock-on search
//    via common/affordance_protocol (its attr_scalar() coerces int/float/bool alike).
//    WIRE-TYPE WARNING for whoever edits these next: an attribute's registered type is part of its CONTRACT
//    with every consumer. table_detection_alive was int 0/1 until 2026-07-21; flipping it to bool without
//    migrating the readers made room_concept throw "INT is not selected, selected is BOOL" at runtime,
//    because it read the raw attrs map with Attribute::dec(). Both readers now use the TYPE-ATTRIBUTED
//    getter (get_attrib_by_name<table_detection_alive_att>), so a future type change is a COMPILE error
//    there instead of a runtime throw. Never change a registered type without migrating every reader.
REGISTER_TYPE(table_roi_offset,             std::reference_wrapper<const std::vector<float>>, false)  // [ox,oy] ∈[-1,1]
REGISTER_TYPE(table_roi_fill,               float,                                            false)  // projected extent frac
REGISTER_TYPE(table_roi_valid,              bool,                                             false)  // projects in front of cam
REGISTER_TYPE(table_detection_alive,        bool,                                             false)  // YOLO firing here
REGISTER_TYPE(table_detection_confidence,   float,                                            false)  // last mask confidence
REGISTER_TYPE(table_frames_since_detection, int,                                              false)  // cycles since fresh mask

// ── Object SUBTYPE (shape model-selection) — generic across concept agents (registered 2026-07-24) ────
//    A free-form string signalling the fitted object's inferred sub-shape, chosen by free-energy / model
//    evidence (e.g. table = "round" | "square"). Free-form so finer sub-subtypes are just longer strings
//    ("round_pedestal", …). Written by the concept agent on its object node; read by the voxelizer to
//    render the matching mesh (e.g. a disc vs a box) and by any consumer that cares about shape.
REGISTER_TYPE(object_subtype,               std::string,                                      false)

// ── Object SHAPE qualifier — generic across concept agents (registered 2026-10-18) ──────────────────────
//    object_subtype now carries the object's CLASS ("table"), so the inferred shape needs its own slot.
//    obj_shape: the winning shape model (e.g. table top = "round" | "square"). obj_shape_prob: the posterior
//    probability of that winner, in [0.5,1] — near 0.5 means the views so far cannot tell the models apart.
//    ABSENT means the agent has not stated a shape, not that the object has none.
REGISTER_TYPE(obj_shape,                    std::string,                                      false)
REGISTER_TYPE(obj_shape_prob,               float,                                            false)  // [0.5,1]

// ── Object IDENTITY: an instance's persistent id (registered 2026-11-01, active_inference) ─────────────────
//    object_uid = (agent_id << 40) | N, where N is the number in the node's name (chair_7 ⇒ N = 7) and agent_id is
//    the writing concept agent's [Agent].id. Issued by common/instance_identity from a counter the agent persists
//    in etc/instance_identity.csv, so it is NEVER re-issued — not within a run, not across restarts — and it is
//    unique across agents with no coordination. Written ONCE by the owning concept agent when the instance is
//    born (or resurrected with its old identity); never changed afterwards, never written by anyone else.
//    Read by the long-term object memory (ltom_agent), the DINO view atlas archive and episodic memory to key an
//    object's history; the node name is for people and logs, the uid is the key.
//    Spec: active_inference/docs/superpowers/specs/2026-11-01-long-term-object-memory-design.md §7.
REGISTER_TYPE(object_uid,                   std::uint64_t,                                    false)

// ── Display-mesh handoff: a concept agent owns its own appearance and publishes the relative asset path(s)
//    on its node; the voxelizer's 3D viewer reads them, loads the mesh (cached by path), and renders it
//    scaled to the node's fitted box — no per-type knowledge in the viewer. Contract for the referenced OBJ:
//    room-frame Z-up, footprint centred at origin (x,y ∈ [-0.5,0.5]), height z ∈ [0,1], front baked to the
//    node's yaw-zero. Paths are RELATIVE (resolved by each consumer against its own assets root, e.g. the
//    voxelizer's meshes/). mesh_texture_path is the optional base-colour image; empty ⇒ flat class colour.
REGISTER_TYPE(mesh_path,                     std::string,                                      false)
REGISTER_TYPE(mesh_texture_path,             std::string,                                      false)
// mesh_color_rgb: [r,g,b] CHROMATICITY (each in [0,1], summing to ~1), the MAP of the concept agent's
//    per-instance appearance belief (common/appearance_belief). DISPLAY ONLY — it never enters any
//    geometric fit. Chromaticity, not raw RGB, because the viewer applies its own ambient+diffuse
//    shading; handing it observed RGB would bake the room's lighting in and then shade it again.
//    The viewer applies it as a NORMALISED MULTIPLICATIVE tint against the asset's own mean
//    chromaticity, so authored inter-material contrast survives and an absent/unconfident belief is
//    the identity. Absent ⇒ render the asset's authored .mtl colours unchanged. Only 3 floats, so a
//    plain vector (no reference_wrapper) — the zero-copy form is for the big per-slice blobs.
REGISTER_TYPE(mesh_color_rgb,                std::vector<float>,                               false)
// color_name / color_prob (registered 2026-11-11): the object's colour NAME, the most probable term of a fixed
//    12-term palette given its appearance belief (common/appearance_belief/colour_name.h), and that posterior
//    probability. Written by the concept agent that owns the object; absent = no colour measured yet.
REGISTER_TYPE(color_name,                    std::string,                                      false)
REGISTER_TYPE(color_prob,                    float,                                            false)

// ── chair-concept / cabinet-concept: same voxel-memory + ROI channel as table-concept above ────
//    These agents are copies of the table_concept pattern and carry the identical interface, so they get
//    the identical types. Readers are common/affordance_protocol (attr_scalar coerces int/float/bool), and
//    no consumer reads them with a raw Attribute accessor — verified 2026-07-21 before choosing bool.
REGISTER_TYPE(chair_roi_offset,               std::reference_wrapper<const std::vector<float>>, false)  // [ox,oy]
REGISTER_TYPE(chair_roi_fill,                 float,                                            false)
REGISTER_TYPE(chair_roi_valid,                bool,                                             false)
REGISTER_TYPE(chair_detection_alive,          bool,                                             false)
REGISTER_TYPE(chair_detection_confidence,     float,                                            false)
REGISTER_TYPE(chair_frames_since_detection,   int,                                              false)
// FRONT-camera sighting, separate from chair_detection_alive (which a ricoh 360° slice also keeps alive and
// which latches for DetectionAliveMaxFrames). Readers: the controller's orient/dwell "did the robot LOOK at it".
//  - chair_front_seen:       the newest mask frame chair_concept processed gave this chair a ZED slice.
//  - chair_front_seen_frame: that frame's mask_frame_id (-1 never) — lets a reader count distinct front looks.
REGISTER_TYPE(chair_front_seen,               bool,                                             false)
REGISTER_TYPE(chair_front_seen_frame,         int,                                              false)
REGISTER_TYPE(door_roi_offset,                std::reference_wrapper<const std::vector<float>>, false)  // [ox,oy]
REGISTER_TYPE(door_roi_fill,                  float,                                            false)
REGISTER_TYPE(door_roi_valid,                 bool,                                             false)
REGISTER_TYPE(door_detection_alive,           bool,                                             false)
REGISTER_TYPE(door_detection_confidence,      float,                                            false)
REGISTER_TYPE(door_frames_since_detection,    int,                                              false)

// ── door INTERACTION channel (written by door_concept, read by the affordance contracts) ─────────
//    The three pragmatic door affordances — approach / open / cross — need a completion predicate, and a
//    predicate can only be written against a quantity that is ON THE GRAPH. These four are that quantity.
//    ★THEY ARE PROBABILITIES AND ANGLES, NOT PROTOCOL FLAGS. The affordance work already established that
//    a protocol event is not evidence: `Delivered` from a door provider means the provider did what it was
//    asked, never that the door moved. So "is it open?" stays a PERCEPTUAL question and the answer that
//    crosses the wire is a probability the consumer can hold a predicate against.
//    ★door_open_prob is MARGINALISED over the leaf-angle posterior, never read off its argmax. Measured
//    2026-09-10 the phi support curve is nearly FLAT (peak 0.007-0.245), so the argmax is noise — and a
//    parameter the data does not identify must not be allowed to drive a decision. See DoorInstance::phi_curve.
// ⚠ALL FOUR CARRY AN OUT-OF-RANGE "NOT MEASURED" SENTINEL: -1 for the probabilities and the angle, -2
// for the signed crossing progress (where -1 is a legitimate reading). ZERO IS A REAL ANSWER for every
// one of them — a shut door, a distant robot, a crossing not begun — so publishing 0 for "we could not
// tell" would make a measurement and its absence the same number, in a channel whose whole purpose is
// telling those apart, and in rows that are copied into a durable CSV and read back months later.
REGISTER_TYPE(door_phi_rad,                   float,                                            false)  // leaf opening angle estimate (rad); 0 = flush in the aperture, -1 = NOT MEASURED
REGISTER_TYPE(door_open_prob,                 float,                                            false)  // P(clear width >= robot passage width), marginalised over the phi posterior
// LEAF GEOMETRY as a belief about THIS face (2026-11-02, user: "leaf opening direction gets stored in LTSM and appears as an
// attribute in the WM instantiated doors"). Written by door_concept on every door node; ltsm persists node attributes, so a
// remembered face carries them and a restored door starts from them. Probabilities, not flags: 0.5 = no information.
REGISTER_TYPE(door_leaf_into_room_prob,      float,                                            false)  // P(the leaf swings INTO the room this door node hangs from); 0.5 = unknown
REGISTER_TYPE(door_leaf_hinge_plus_prob,     float,                                            false)  // P(the hinge is at the +x end of the aperture, in this door node's own frame); 0.5 = unknown
REGISTER_TYPE(door_reach_prob,                float,                                            false)  // P(the robot is inside this door's actuation zone), under the pose covariance
REGISTER_TYPE(door_crossing_progress,         float,                                            false)  // -1..+1 along the aperture normal, signed against the side held when the cross claim was made
REGISTER_TYPE(door_cross_exec_prob,         float,                                            false)  // P(the cross is EXECUTABLE from the robot's current pose) = P(at the door) x P(swept corridor clear of the leaf) x P(passable); the cross contract's pre: clause. -1 = NOT MEASURED
// ── DOOR MEMORY (2026-11-13, active_inference spec 2026-11-13-door-memory-through-ltsm-design.md) ─────────────────
// Written by door_concept on its own door nodes; ltsm archives them with the node (eviction twin copies every attr) and
// copies them onto the `remembered_door` metaconcept notes it posts when the room is recalled.
REGISTER_TYPE(door_exist_evidence, float,    false)   // existence memory: PlaceBelief L_evidence (log-odds)
REGISTER_TYPE(door_exist_physical, float,    false)   // its physical part (actuation, crossing)
REGISTER_TYPE(door_crossed,        bool,     false)   // the place was crossed: proof for ever
REGISTER_TYPE(door_seen_ms,        uint64_t, false)   // wall-clock ms of the last detection (the age of door_exist_evidence)
REGISTER_TYPE(door_sighted_ms,     uint64_t, false)   // wall-clock ms of the last SIGHTING (the change hazard's exposure)
REGISTER_TYPE(door_place_sd,       float,    false)   // sigma of the aperture centre along its wall (m)
REGISTER_TYPE(door_height_sd,      float,    false)   // posterior sd of the fitted height (m)
REGISTER_TYPE(door_phi_sd,         float,    false)   // sigma of door_phi_rad (rad)
REGISTER_TYPE(door_view_ledger,    std::reference_wrapper<const std::string>, false)   // ViewLedger::serialise(): one trial per viewpoint
REGISTER_TYPE(door_visit,          int,      false)   // place-table visit counter
REGISTER_TYPE(door_adopted,        bool,     false)   // on a remembered_door note: door_concept restored it; ltsm deletes it
// Door NAMES and the change hazard through LTSM (2026-11-15): door_concept writes them on its own agent node; ltsm keeps the
// merge of all it has seen on its memory node ltsm_door_memory (persisted) and hands them back in ltsm_topology at the next start.
REGISTER_TYPE(door_next_index,    uint64_t, false)   // the next fresh door_<N> (names are never reused)
REGISTER_TYPE(door_change_hazard, std::reference_wrapper<const std::vector<float>>, false)   // [changes, exposure s]: the Gamma posterior of the door-change hazard
REGISTER_TYPE(interaction_node_id,            std::uint64_t,                                    false)  // affordance → the node defining the robot-object pose (an interaction anchor hanging from the robot)

// ── PASSAGE HISTORY: the crossing record (door_concept writes) and the belief over it (ltsm_agent) ──
//    A doorway is crossed many times over a robot's life, and what is learned by crossing it — was it
//    passable without asking anyone, did an open request work — is a property of the DOORWAY, not of
//    either room it joins. ltsm_agent's abstract passage node (`metaconcept` / object_subtype
//    "passage", frameless, `match`-linked to the per-room door faces) is what owns it.
//
//    ★TWO WRITERS, TWO DISJOINT SETS, AND THAT IS THE DESIGN. The `passage_*` block below is written
//    ONLY by door_concept, on its own live door node, one record per completed crossing attempt; the
//    `passage_pass_*` / `passage_open_*` block is written ONLY by ltsm_agent, on its memory-side
//    passage node, after harvesting. Neither agent writes the other's attributes. That is what makes
//    both safe against `update_node` being a whole-node replace: nobody read-modify-writes a counter
//    that somebody else also increments.
//
//    ★THE BELIEF IS A CONJUGATE POSTERIOR, NOT A TALLY — MODEL_HISTORY.md §4 already prescribes this
//    shape (a constant false-alarm rate became an inferred p_FA(place × bearing): counts plus a
//    conjugate posterior, no event log). Two Betas are what an honest pragmatic price needs: a
//    probability WITH its uncertainty. Three crossings that all worked and thirty that all worked are
//    the same number and very different confidence, and a price computed from the first as if it were
//    the second is exactly the over-valuation that made a standing offer win contests it did not
//    deserve (see aff_max_yaw_rate's note). The per-crossing detail lives in an append-only CSV.
//
//    ★passage_seq IS NOT DECORATION. Harvest happens once per room departure, so a crossing that does
//    not lead to a new room would otherwise be silently uncounted. A GAP in the sequence says crossings
//    were missed, which is a different fact from "there were fewer crossings" — and a counter that
//    conflates the two is not a null result (see residual-marking-vs-clearing for that lesson in full).
REGISTER_TYPE(passage_seq,              int,                                              false)  // monotonic per door node, one per completed crossing attempt
REGISTER_TYPE(passage_datetime,         std::string,                                      false)  // ISO-8601 local (rc::provenance creation_datetime format)
REGISTER_TYPE(passage_passable,         bool,                                             false)  // the aperture was judged passable
// ★DID THE ROBOT ACTUALLY GO THROUGH — ITS OWN BOOL, NEVER A WORD INSIDE passage_outcome.
// The record is keyed on the JUDGEMENT (the doorway was assessed), not on the crossing, and that is
// what makes the belief a measurement instead of an artefact: a record written only when a passage
// HAPPENED has passable == true by construction, so β never moves and the posterior converges to
// "this doorway is always passable" — most confidently for a door that is usually SHUT, because the
// rare times it was open are the only times it is ever sampled. A door approached and found shut,
// not opened and not crossed, is the only evidence β will ever get. Same defect as a gate audited by
// its own statistic, and as a counter that conflates "refused" with "never asked".
// It is a separate attribute because a boolean smuggled into a free string is precisely the return
// channel the affordance protocol deadlocked on (see aff_outcome above): the consumer could say THAT
// it was executing and never WHAT, and no term in either agent's state could reveal the disagreement.
REGISTER_TYPE(passage_crossed,          bool,                                             false)  // the robot went through during this judgement episode
REGISTER_TYPE(passage_open_prob,        float,                                            false)  // marginalised over the leaf-angle posterior, never its argmax
REGISTER_TYPE(passage_clear_span_m,     float,                                            false)
REGISTER_TYPE(passage_body_width_m,     float,                                            false)  // what the span was judged against
REGISTER_TYPE(passage_open_requested,   bool,                                             false)
REGISTER_TYPE(passage_open_answer,      std::string,                                      false)  // what the provider answered — NOT whether the door moved
REGISTER_TYPE(passage_outcome,          std::string,                                      false)  // the cross affordance's aff_outcome, one of the 7 protocol words
REGISTER_TYPE(passage_duration_s,       float,                                            false)
// ★THE EVIDENCE, IN NATS — log p(what we saw | passable) − log p(what we saw | blocked). THIS, and not
// passage_open_prob, is what a belief over the doorway must be updated from.
// A marginal probability folded as soft counts (α += p, β += 1−p) adds one count of mass per visit
// however little the visit discriminated, so the variance shrinks at the same rate whether or not
// anything was learnt: 100 uninformative visits at p=0.5 give Beta(51,51), i.e. "50/50 to ±5%", which
// nobody measured. The exact update is a mixture of Beta(α+1,β) and Beta(α,β+1) weighted by the
// likelihoods; with llr == 0 it is an EXACT no-op (Beta(1,1) after those same 100 visits, sd 0.289),
// and with llr large it is a full count. The posterior MEAN is identical either way — only the
// variance differs, and the variance is the half a pragmatic price needs.
// ★LOG, AND SATURATED, because that is already the fleet's convention rather than a new estimator:
// common/existence_belief accumulates in log-odds with explicit llr_occ/llr_free and a tanh saturate()
// (existence_belief.h:103,127-128,187), and scales by P(detect) instead of gating on it. An unbounded
// ratio from one freak frame is the obvious way this goes wrong, so the same saturation applies here.
// ⚠IT MUST BE NORMALISED PER LEAF-ANGLE HYPOTHESIS BY THE VISIBLE SAMPLE COUNT. Raw silhouette support
// is NOT comparable across phi: an opened leaf swings OUT of the camera's view, and this agent measured
// exactly that (occ 207 → 0, free_eff 0 → 33, as the leaf was projected out into the room). Un-normalised,
// a genuinely OPEN door yields low support at large phi for visibility reasons alone, the ratio inverts,
// and the belief learns the opposite of the truth — confidently. n_detectable per hypothesis is already
// tracked by the silhouette channel; divide by it.
REGISTER_TYPE(passage_llr,              float,                                            false)  // nats: log p(obs|passable) − log p(obs|blocked); 0 = this visit discriminated nothing
// ★WAS THE EPISODE CLOSED, OR CUT? A visit ends by leaving the assessment zone or by crossing. A robot
// that parks inside the zone and never leaves would hold one open for ever and emit nothing — a failure
// that looks like "no data" rather than "bad data", and which a contiguous passage_seq cannot reveal. So
// an open episode is flushed on shutdown and on instance retirement, and says so here.
// Its own bool, NOT a word inside passage_outcome: a flag smuggled into a free string is the return
// channel the affordance protocol deadlocked on, and re-inventing that in the same week would be careless.
REGISTER_TYPE(passage_episode_cut,      bool,                                             false)  // true ⇒ flushed early, the judgement is partial
// ltsm_agent's side: the belief derived from the records above, on the memory passage node.
REGISTER_TYPE(passage_pass_alpha,       float,                                            false)  // Beta over p(passable without intervention)
REGISTER_TYPE(passage_pass_beta,        float,                                            false)
REGISTER_TYPE(passage_open_alpha,       float,                                            false)  // Beta over p(an open request succeeds | requested)
REGISTER_TYPE(passage_open_beta,        float,                                            false)
REGISTER_TYPE(passage_crossings,        int,                                              false)
REGISTER_TYPE(ltsm_topology,           std::string,                                      false)  // JSON summary of remembered rooms + passages, on ltsm's `ltsm_topology` node
REGISTER_TYPE(passage_last_datetime,    std::string,                                      false)
REGISTER_TYPE(passage_seq_last,         int,                                              false)  // last sequence harvested, so gaps stay visible
REGISTER_TYPE(cabinet_roi_offset,             std::reference_wrapper<const std::vector<float>>, false)  // [ox,oy]
REGISTER_TYPE(cabinet_roi_fill,               float,                                            false)
REGISTER_TYPE(cabinet_roi_valid,              bool,                                             false)
REGISTER_TYPE(cabinet_detection_alive,        bool,                                             false)
REGISTER_TYPE(cabinet_detection_confidence,   float,                                            false)
REGISTER_TYPE(cabinet_frames_since_detection, int,                                              false)

// ── table-concept inference outputs (written by table-concept) ────────────────────────────────
REGISTER_TYPE(free_energy,         float,                                             false)
REGISTER_TYPE(model_stable,        bool,                                              false)
REGISTER_TYPE(model_generation,    int,                                               false)
REGISTER_TYPE(model_uncertainty,   float,                                             false)
REGISTER_TYPE(request_full_sample, bool,                                              false)

// ── epistemic action proposal (written by table-concept, read by mission-controller) ────────
REGISTER_TYPE(epistemic_target_x_m,   float,                                             false)
REGISTER_TYPE(epistemic_target_y_m,   float,                                             false)
REGISTER_TYPE(epistemic_target_yaw_rad,float,                                            false)
REGISTER_TYPE(epistemic_target_epoch, int,                                               false)  // bumps on a CONTENT change of the standing offer, see AffordanceManager::Target::epoch
// Consumer -> affordance "executing" edge: which proposal it accepted and the pose it is actually
// driving to, after its own repairs. See AffordanceManager::publish_executing / read_executing.
REGISTER_TYPE(executing_epoch,          int,                                               false)
REGISTER_TYPE(executing_target_x_m,     float,                                             false)
REGISTER_TYPE(executing_target_y_m,     float,                                             false)
REGISTER_TYPE(executing_target_yaw_rad, float,                                             false)
REGISTER_TYPE(epistemic_gain,          float,                                             false)
REGISTER_TYPE(epistemic_pending,       bool,                                              false)

// ── affordance REFUSAL (written by the consumer, read by the producer) ───────────────────────
// "I could not get there." Distinct from a completion in the one way that matters: Completed means
// OBSERVED — update the belief, reset the neglect clock; Refused means NOT ATTEMPTED — change nothing
// that is believed, only where to stand. Conflating them makes an agent confident about something it
// never saw. The refusal retires the current offer; the producer publishes a different standpoint when
// it has one, and publish_target already declines to re-arm an unchanged target, so an unchanged
// proposal is simply not news and the exchange terminates without a handshake.
// The POSE is carried so the producer can exclude that viewpoint from its next ranking instead of
// re-deriving the same best answer and being refused again. It is the pose AS PUBLISHED, before any
// consumer-side repair moved it.
REGISTER_TYPE(epistemic_refused,       bool,                                              false)
REGISTER_TYPE(epistemic_refused_x_m,   float,                                             false)
REGISTER_TYPE(epistemic_refused_y_m,   float,                                             false)

// ── semantic labeling attributes (written by voxelizer, read by table-concept) ───────────────
REGISTER_TYPE(mask_frame_id,          int,                                               false)
REGISTER_TYPE(mask_count,             int,                                               false)
REGISTER_TYPE(mask_labels,            std::reference_wrapper<const std::string>,         false)
REGISTER_TYPE(mask_label_ids,         std::reference_wrapper<const std::vector<float>>,  false)
REGISTER_TYPE(mask_confidences,       std::reference_wrapper<const std::vector<float>>,  false)
REGISTER_TYPE(mask_support_offsets,   std::reference_wrapper<const std::vector<float>>,  false)
REGISTER_TYPE(mask_support_points,    std::reference_wrapper<const std::vector<float>>,  false)
REGISTER_TYPE(mask_centroids_xyz,     std::reference_wrapper<const std::vector<float>>,  false)
REGISTER_TYPE(mask_bbox_min_xyz,      std::reference_wrapper<const std::vector<float>>,  false)
REGISTER_TYPE(mask_bbox_max_xyz,      std::reference_wrapper<const std::vector<float>>,  false)
// ── mask channel, continued (registered 2026-07-22 so voxelizer/graph_publisher.cpp and common/mask_ingestor
//    can use the TYPE-ATTRIBUTED API instead of runtime_checked_* string writes / attrs.find()+dec() reads.
//    ⚠ mask_timestamp_ms is uint64_t — the ingestor reads it with ->uint64(); do NOT copy the mask_frame_id
//    int pattern for it. The vector<float> ones use reference_wrapper for zero-copy reads, matching the block
//    above; they are still SET by passing a plain std::vector<float> by value. ──
REGISTER_TYPE(mask_timestamp_ms,      std::uint64_t,                                     false)
REGISTER_TYPE(mask_support_points_cam,std::reference_wrapper<const std::vector<float>>,  false)
REGISTER_TYPE(mask_pixels_xy,         std::reference_wrapper<const std::vector<float>>,  false)
REGISTER_TYPE(mask_pixel_offsets,     std::reference_wrapper<const std::vector<float>>,  false)
REGISTER_TYPE(mask_has_depth,         std::reference_wrapper<const std::vector<float>>,  false)
REGISTER_TYPE(mask_source,            std::reference_wrapper<const std::vector<float>>,  false)
REGISTER_TYPE(mask_azimuth,           std::reference_wrapper<const std::vector<float>>,  false)
REGISTER_TYPE(mask_depth_var,         std::reference_wrapper<const std::vector<float>>,  false)
REGISTER_TYPE(mask_motion_dotd,       std::reference_wrapper<const std::vector<float>>,  false)
REGISTER_TYPE(mask_motion_bias,       std::reference_wrapper<const std::vector<float>>,  false)
REGISTER_TYPE(mask_motion_var,        std::reference_wrapper<const std::vector<float>>,  false)
REGISTER_TYPE(mask_trunc_frac,        std::reference_wrapper<const std::vector<float>>,  false)
REGISTER_TYPE(mask_centroid_radius,   std::reference_wrapper<const std::vector<float>>,  false)
REGISTER_TYPE(mask_range,             std::reference_wrapper<const std::vector<float>>,  false)
REGISTER_TYPE(mask_cam_twist,         std::reference_wrapper<const std::vector<float>>,  false)
// ── per-mask APPEARANCE channel (registered 2026-07-27; written by voxelizer/graph_publisher.cpp, read by
//    common/mask_ingestor → the concept agents' appearance belief). One summary per slice, NOT per pixel:
//    mask_color_rgb  — 3 per slice: median CHROMATICITY (R,G,B)/(R+G+B) over the slice's interior grid cells.
//                      Chromaticity because it is invariant to the per-frame illumination gain by
//                      construction, which is the dominant nuisance in observed pixel colour.
//    mask_color_var  — 3 per slice: BETWEEN-CELL variance of that chromaticity. This is the honest
//                      uncertainty: neighbouring pixels on one surface are massively correlated, so a
//                      per-pixel variance would collapse σ like 1/√N and make the channel absurdly
//                      overconfident. Aggregating per grid cell handles the correlation by construction.
//    mask_color_neff — 1 per slice: count of contributing INTERIOR cells (a cell counts only if its
//                      4-neighbours are also occupied, which erodes the silhouette boundary for free and
//                      so keeps background bleed out). 0 ⇒ no colour information this frame; consumers
//                      simply gain nothing, no branch needed. A far/small object yields few cells and
//                      therefore little information — a range gate falls out of the model, not an if.
REGISTER_TYPE(mask_color_rgb,         std::reference_wrapper<const std::vector<float>>,  false)
REGISTER_TYPE(mask_color_var,         std::reference_wrapper<const std::vector<float>>,  false)
REGISTER_TYPE(mask_color_neff,        std::reference_wrapper<const std::vector<float>>,  false)
// mask_color_lum (registered 2026-11-11, object colour names): 3 per slice — median BRIGHTNESS (R+G+B)/(3*255) over
//    the interior cells, its between-cell variance, and its own cell count (a pure-black cell has brightness but no
//    chromaticity, so it counts here and not in mask_color_neff). Chromaticity alone cannot tell black/grey/white apart.
REGISTER_TYPE(mask_color_lum,         std::reference_wrapper<const std::vector<float>>,  false)
REGISTER_TYPE(mask_frame_dt_s,        float,                                             false)
REGISTER_TYPE(mask_rt_lag_s,          float,                                             false)
REGISTER_TYPE(mask_rt_gap_s,          float,                                             false)
// ── human skeleton channel (voxelizer → human_concept / robot_concept viewer). skeleton_timestamp_ms is
//    uint64_t (read via ->uint64()), same trap as mask_timestamp_ms. ──
REGISTER_TYPE(skeleton_frame_id,      int,                                               false)
REGISTER_TYPE(skeleton_timestamp_ms,  std::uint64_t,                                     false)
REGISTER_TYPE(skeleton_count,         int,                                               false)
REGISTER_TYPE(skeleton_ids,           std::reference_wrapper<const std::vector<float>>,  false)
REGISTER_TYPE(skeleton_kp_xyz,        std::reference_wrapper<const std::vector<float>>,  false)
REGISTER_TYPE(skeleton_kp_conf,       std::reference_wrapper<const std::vector<float>>,  false)

// ── dense semantic segmentation label map (ADE20K-150). Written LOW-FREQUENCY by voxelizer on a
//    'semantic' node under 'zed'. semantic_labels is CV_8UC1 class ids, row-major, at the ZED IMAGE
//    resolution (already unletterboxed) → a consumer reads label = semantic_labels[v*width + u] directly.
REGISTER_TYPE(semantic_labels,        std::reference_wrapper<const std::vector<uint8_t>>, false)
REGISTER_TYPE(semantic_width,         int,                                                false)
REGISTER_TYPE(semantic_height,        int,                                                false)
REGISTER_TYPE(semantic_timestamp_ms,  uint64_t,                                           false)
REGISTER_TYPE(semantic_frame_id,      int,                                                false)

// ── graded semantic POSTERIOR, alongside the argmax label map above. Written by retina from the
//    YOLO26-sem "-probs" export, which exposes a `class_probs` output for a SUBSET of ADE20K classes
//    (the model's own `prob_class_ids` metadata names them: wall, cabinet, door, shelf, hood).
//    Purpose: an absence has to cost something. A concept agent that sees no mask on a frame samples
//    max P(class) over its own projected silhouette and weights the absence by it, instead of treating
//    "no detection" as "not there" — a hard classifier's silence is not evidence of absence.
//    Layout: semantic_class_probs is K planes of prob_height x prob_width, row-major, plane-major
//    (plane k at offset k*h*w), each in [0,1]. Normalised image coords: a plane maps onto the SAME
//    frame as semantic_labels, so a consumer samples at (u/width, v/height) and scales into w x h.
//    It is COARSE on purpose (80x80x5 = 128 kB at ~2 Hz, ~14x under the dense label blob).
//    class ids go as FLOAT: cortex registers no int-vector type (mask_label_ids sets the precedent).
REGISTER_TYPE(semantic_class_probs,   std::reference_wrapper<const std::vector<float>>,   false)
REGISTER_TYPE(semantic_prob_class_ids,std::reference_wrapper<const std::vector<float>>,   false)
REGISTER_TYPE(semantic_prob_width,    int,                                                false)
REGISTER_TYPE(semantic_prob_height,   int,                                                false)

// ── affordance / viewpoint CONTRACT (common/affordance_protocol.h, written by EVERY concept agent) ──
//    Registered 2026-07-24 so write_contract()/write_viewpoint() use the TYPE-ATTRIBUTED setters instead
//    of runtime_checked_* string writes (see CLAUDE.md). The read side (read_contract/attr_scalar/
//    attr_string) does defensive attrs.find() lookups with defaults and coerces int/float/bool alike, so
//    it is type-agnostic and unaffected by this. Scalars=float, counts=int, names/enum-strings=std::string,
//    packed lists='|'-joined std::string or std::vector<float>.
REGISTER_TYPE(aff_policy,               std::string,                                      false)
REGISTER_TYPE(aff_err_vec_attr,         std::string,                                      false)
REGISTER_TYPE(aff_scalar_attr,          std::string,                                      false)
REGISTER_TYPE(aff_scalar_target,        float,                                            false)
REGISTER_TYPE(aff_valid_attr,           std::string,                                      false)
REGISTER_TYPE(aff_goal_attrs,           std::string,                                      false)  // '|'-joined names
REGISTER_TYPE(aff_goal_ops,             std::string,                                      false)  // '|'-joined ops
REGISTER_TYPE(aff_goal_values,          std::vector<float>,                               false)
REGISTER_TYPE(aff_goal_stable_n,        int,                                              false)
REGISTER_TYPE(aff_timeout_ms,           float,                                            false)
REGISTER_TYPE(aff_on_fail,              std::string,                                      false)
REGISTER_TYPE(aff_max_vel,              float,                                            false)  // m/s
REGISTER_TYPE(aff_max_omega,            float,                                            false)  // rad/s
REGISTER_TYPE(aff_max_yaw_rate,         float,                                            false)  // rad/s -- caps the manoeuvre's OWN rotation rate (see Contract::max_yaw_rate), distinct from aff_max_omega (observe rate)
REGISTER_TYPE(aff_view_object_relative, int,                                              false)  // 0/1 flag
REGISTER_TYPE(aff_view_faces,           std::string,                                      false)  // '|'-joined faces
REGISTER_TYPE(aff_view_face_gains,      std::vector<float>,                               false)
REGISTER_TYPE(aff_view_standoff_min,    float,                                            false)
REGISTER_TYPE(aff_view_standoff_max,    float,                                            false)
REGISTER_TYPE(aff_view_framing_fill,    float,                                            false)
REGISTER_TYPE(aff_view_sigma_star,      std::vector<float>,                               false)

// WHY the affordance ended, stamped by the EXECUTOR at the terminal transition and read by the
// producer. "" / absent = not terminal yet.
//   satisfied — the completion predicate held for stable_n cycles: an OBSERVATION happened, so the
//               producer may update its belief and reset the neglect clock
//   timeout   — the predicate never held within aff_timeout_ms: nothing was observed
//   refused   — the consumer could not get there (see epistemic_refused_*): not attempted at all
//   abandoned — the operator or a higher-priority interrupt ended it
// ★ Completed is NOT NEUTRAL, and this attribute is the whole point: without it a producer cannot
// distinguish "I looked and saw" from "I gave up", so it books an observation it never got and
// retires the very affordance that would have gone back for it. Three agents currently make exactly
// that conflation because the wire carries no way to tell them apart.
REGISTER_TYPE(aff_outcome,              std::string,                                      false)

// WHICH AFFORDANCE THIS IS, in the producer's own vocabulary: "approach", "open", "cross", … and
// "epistemic" for the one-per-object look-at-it offer every concept agent has always published.
// ★IT IS A LABEL, NEVER A DISPATCH KEY. The executor stays generic — it runs the Contract, and the
// contract says everything it needs. This exists so a human reading the graph, a dashboard, and the
// producer's own logs can tell four sibling nodes under one door apart without parsing node names,
// which is the thing DSR is allowed to rename on a restart collision.
REGISTER_TYPE(aff_kind,                 std::string,                                      false)

// ── PARAMETERISED AFFORDANCES: the options a producer offers inside ONE node (2026-10-18) ────────
// "Approach the table from the right" is one action with a parameter, not a node per side. The
// producer lists the options it CAN serve — only those — each with its own pose; the node's
// epistemic_target_* stays the DEFAULT option, so a consumer that knows nothing of options still
// drives somewhere valid. The four vectors are parallel: names[i] is served at (x[i], y[i], yaw[i]),
// and names[0] IS the default (the same pose as epistemic_target_*).
// The consumer picks one by writing executing_option on its `executing` edge, and drives to that
// option's pose (written, as always, in executing_target_*). Absent / "" = the default.
// ★Still "the object proposes": a consumer may only choose a name the producer listed.
REGISTER_TYPE(aff_option_names,         std::string,                                      false)  // comma-separated
REGISTER_TYPE(aff_option_x_m,           std::reference_wrapper<const std::vector<float>>,  true)
REGISTER_TYPE(aff_option_y_m,           std::reference_wrapper<const std::vector<float>>,  true)
REGISTER_TYPE(aff_option_yaw_rad,       std::reference_wrapper<const std::vector<float>>,  true)
REGISTER_TYPE(executing_option,         std::string,                                      false)  // on the executing EDGE

// ── human-concept + bottle-concept detection channel (mirror of table/chair/cabinet above; bool alive per
//    the WIRE-TYPE note there, read only via attr_scalar/type-attributed getters) ─ registered 2026-07-24 ─
REGISTER_TYPE(human_detection_alive,       bool,                                          false)
REGISTER_TYPE(human_detection_confidence,  float,                                         false)
REGISTER_TYPE(bottle_detection_alive,      bool,                                          false)
REGISTER_TYPE(bottle_detection_confidence, float,                                         false)

// ── residual-concept footprint hull (written by residual_scene_graph.cpp) ─ registered 2026-07-24 ──────
REGISTER_TYPE(footprint_hull,           std::reference_wrapper<const std::vector<float>>, false)  // [x,y]×V polygon

// ── kinova arm joint-buffer channel (kinova_controller) ─ registered 2026-07-24 ───────────────────────
//    ⚠ joint_buffer_base_ms is uint64_t (ring base stamp, ms) — read via ->uint64(), NOT the int pattern.
REGISTER_TYPE(joint_buffer_base_ms,      std::uint64_t,                                   false)
REGISTER_TYPE(joint_buffer_stamp_off_ms, std::vector<float>,                              false)  // per-sample ms offset
REGISTER_TYPE(joint_buffer_q,            std::vector<float>,                              false)  // [dof]×N flattened
REGISTER_TYPE(joint_buffer_dof,          int,                                             false)

// ── media-plane self-report attrs on sensor nodes (robot_concept) ─ registered 2026-07-24 ─────────────
//    media_descriptor = per-node stream descriptor JSON; media_ice_port = relayed Ice port (string). Both
//    read via ->str(). The GENERIC helpers in common/media_transport.h + sensor_media_publisher.h that take
//    a runtime attr_name PARAM stay runtime_checked (dynamic name → no compile-time alias).
REGISTER_TYPE(media_descriptor,         std::string,                                      false)
REGISTER_TYPE(media_ice_port,           std::string,                                      false)

// ── perception card on each concept agent's OWN agent node ─ registered 2026-10-31 ──────────────────
//    The agent's sensor model A, p(o|s), made queryable: a small JSON written by the concept agent ITSELF
//    from the config it actually runs with. It holds:
//      - its kind level (mass < countable < articulated < animate);
//      - its channels (zed/helios/bpearl/ricoh), each marked identity | occupancy | both;
//      - typical geometry;
//      - per-subtype detector envelope and named terms from the closed list in common/perception_card/card.h;
//      - blind spots and calibration state.
//    The shared evaluator in common/perception_card/ turns card + world + a HYPOTHETICAL object/viewpoint
//    into P(notice), P(recognise) and the limiting factor. chat_agent's can_see reads it.
//    Writer: only the owning agent, and only on change (startup, config change, envelope fit / blind-spot map
//    save). Mirrored to <agent>/etc/perception_card.json, so readers also work before this attribute exists.
//    Design: active_inference/docs/superpowers/specs/2026-10-31-perception-cards-design.md.
REGISTER_TYPE(perception_card,          std::string,                                      false)

// ── level-2 arrangement channel (ring_metaconcept) ─ registered 2026-07-26 ───────────────────────
// The TOP-DOWN message from a meta-concept to its constituent objects: the arrangement's empirical
// prior on each member's pose. Written ONLY by the rig agent, onto the non-RT `group_member` edge
// rig→member; the member agents READ it and fuse it precision-weighted (they never write it).
//
// ★It rides an EDGE, not the member node, and that is a correctness requirement rather than taste.
// CRDTSyncEngine::update_node_raw resets every attribute present in the local registry but ABSENT
// from the submitted node — so a member agent doing get_node → modify → update_node with a copy
// fetched before the rig's delta arrived would silently DELETE the prior from its own node. The rig
// is the sole writer of the edge, so on an edge the message cannot be clobbered.
REGISTER_TYPE(rig_id,                   std::uint64_t,                                    false)  // authoring rig node (staleness / multi-rig)
REGISTER_TYPE(rig_stamp_ms,             std::uint64_t,                                    false)  // wall-clock ms the message was written
REGISTER_TYPE(rig_slot_index,           int,                                              false)  // which slot this member occupies
REGISTER_TYPE(rig_yaw_prior,            float,                                            false)  // cavity facing yaw, in the MEMBER's own yaw convention (rad)
REGISTER_TYPE(rig_yaw_kappa,            float,                                            false)  // its precision = p_ring / facing_var (rad⁻²); 0 ⇒ inert
REGISTER_TYPE(rig_slot_x,               float,                                            false)  // predicted slot position — radial prior (Phase 2)
REGISTER_TYPE(rig_slot_y,               float,                                            false)
REGISTER_TYPE(rig_slot_info_xx,         float,                                            false)  // its precision (Phase 2)
REGISTER_TYPE(rig_slot_info_yy,         float,                                            false)

// ── the rig node's own latent (viewers, and the table's round-vs-square prior) ────────────────────
REGISTER_TYPE(rig_schema,               std::string,                                      false)  // arrangement schema, e.g. "ring"
REGISTER_TYPE(rig_radius,               float,                                            false)  // fitted ring radius (m)
REGISTER_TYPE(rig_n_slots,              int,                                              false)  // evidence-selected slot count
REGISTER_TYPE(rig_logodds,              float,                                            false)  // ring vs independent-objects log-Bayes factor
REGISTER_TYPE(rig_shape_round_logodds,  float,                                            false)  // → table round-vs-square prior (Phase 2)

// ── ARRANGEMENT END PRIORS ─ registered 2026-08-11 ───────────────────────────────────────────────
// Where a member's two ENDS should be, so that a chain of members forms one continuous shape with no
// gap and no overlap at the joints. Room-frame target points; the member projects each onto its own
// chart, which keeps the message free of any assumption about the member's internal parameterisation.
//
// ★Why the ENDS and not the sizes. A run of kitchen carcasses presents one continuous front surface —
// where one cabinet ends and the next begins has no gap, no edge and no depth step, so the seams are
// not faint in the sensor data, they are ABSENT. That split cannot be recovered from a single member
// at any quality of sensing; only something seeing the whole arrangement can supply it. And the ends
// are exactly where a member has no opinion of its own: cabinet_concept declares t0/t1 FREE, with no
// prior at all, while depth is already over-determined by mask data (a standing depth prior was
// measured to be worth 1.3% against it). So this channel speaks where nothing else is speaking —
// and it corrects the sizes as a side effect, since moving an end hands a neighbour's points back to
// the neighbour and the fit follows.
//
// info is 1/σ² in m⁻². 0 (or absent) ⇒ inert, and the consumer ignores that end. Scaled by the
// arrangement's own existence probability, so a frame that is unsure pushes softly.
// ★The producer must DOWN-DATE its outstanding message before reading a member's reply, or the pair
// will converge on the frame's own echo (FACTORIZATION_ANCHORS.tex §5.1-5.2).
REGISTER_TYPE(rig_end_lo_x,             float,                                            false)
REGISTER_TYPE(rig_end_lo_y,             float,                                            false)
REGISTER_TYPE(rig_end_lo_info,          float,                                            false)
REGISTER_TYPE(rig_end_hi_x,             float,                                            false)
REGISTER_TYPE(rig_end_hi_y,             float,                                            false)
REGISTER_TYPE(rig_end_hi_info,          float,                                            false)

// ── OBJECT SIZE UNCERTAINTY ─ registered 2026-08-10 ──────────────────────────────────────────────
// The missing half of what a concept agent publishes about its instance. Every agent already writes
// width_m/depth_m/height_m, and an rt_covariance for the POSE — but nothing at all for the SIZE. So a
// consumer had no way to tell a 2.2 m well-observed run from a 0.4 m glimpse, and had to treat every
// producer's dimensions as equally certain.
//
// [var_width, var_depth, var_height], m² — the diagonal of the producer's own posterior over the
// three attributes of the SAME name on that node. Cross-terms are deliberately omitted: no current
// consumer uses them, and a covariance we do not populate is worse than one we do not claim.
//
// ★Why it matters concretely (kitchen_metaconcept, 2026-08-10): fitting a kitchen's shared worktop
// plane, two runs of the SAME kitchen reported tops 14 cm apart. With no per-member variance the fit
// had to weight them by RUN LENGTH as a proxy for fit quality — and length is a poor proxy, since a
// long run can still be badly fitted. The consensus plane was consequently dragged ~5 cm below the
// majority by one bad member. Publishing this fixes the weighting, lets an outlier be recognised as
// one, and supplies the own-precision term a level-2 agent needs to DOWN-DATE its own message before
// reading a member's reply (the self-confirmation guard — SCHEMA_GENERALITY_TODO.md §2.5).
//
// Producers must publish the BELIEF's own marginal variances, never a constant. Absent ⇒ the consumer
// falls back to its own (wide) assumption, so this is backward compatible.
REGISTER_TYPE(object_size_variance,     std::reference_wrapper<const std::vector<float>>,  false)

// ── node PROVENANCE: when was this node born? ─ registered 2026-08-06 ────────────────────────────
// Every node an active_inference agent inserts is stamped at creation with BOTH forms, by
// common/graph_provenance/creation_stamp.h (rc::provenance::stamp_creation), called immediately
// before insert_node:
//   timestamp_creation  (already registered above, in the Agents block) — ms since the Unix epoch.
//                       The machine-readable one: an age or a lifetime is then a subtraction.
//   creation_datetime   — the SAME instant as local civil time, ISO-8601 with UTC offset, e.g.
//                       "2026-08-06T14:32:07.512+0200". The human-readable one: this is what the
//                       DSR graph viewer's attribute table shows, where a bare epoch count tells
//                       nobody anything.
// Written ONCE, before the node exists in the graph, and never touched again. A re-acquired object
// (died, then seen again) legitimately gets a NEW stamp — it is a new node with a new id, and the
// name is the only thing that carries over. Do not refresh either on update_node.
REGISTER_TYPE(creation_datetime,        std::string,                                      false)


// ── THE CONTROLLER'S MISSION NODE — registered 2026-10-17 ─────────────────────────────────────
// active_inference: chat_agent/docs/mission_language_2026-10-13.md §3.6 and
// the chat's plan window. The controller owns one node,
// `controller_mission` (type intention, Shadow --has--> it), describing the mission it runs, whatever its
// source (chat, remote_cmd.txt, panel). Reused there: current_intention = the mission IR (JSON),
// state = in_progress · completed · failed|<step>|<outcome> · aborted|<outcome>, bt_state = the current
// step line, timestamp_agent = the mission's start time. Written ONLY on change. (The episodic memory's
// controller journal is a separate attribute, em_journal.)
REGISTER_TYPE(mission_serial,       int,                                              false)  // +1 per mission the controller starts
REGISTER_TYPE(mission_source,       std::string,                                      false)  // chat · remote · panel
REGISTER_TYPE(mission_progress,     std::reference_wrapper<const std::string>,        false)  // JSON: every step's state/outcome/attempt/iteration/t0/t1

// ── EPISODIC MEMORY — registered 2026-10-17 ───────────────────────────────────────────────────
// active_inference: docs/superpowers/specs/2026-10-17-episodic-memory-design.md. The controller publishes
// its journal (missions, step attempts, claims, drive mode) on its own `em_journal` node (type intention,
// Shadow --has--> it); episodic_agent owns the domain-4 graph: one node per today's commitment record,
// one per all-time statistics key.
REGISTER_TYPE(em_journal,           std::string,                                      false)  // controller's em_journal node: journal wire (common/episodic/em_journal.h)
REGISTER_TYPE(em_record,            std::string,                                      false)  // domain-4 episode node: one Record as JSON (common/episodic/em_schema.h)
REGISTER_TYPE(em_stats,             std::string,                                      false)  // domain-4 stats node: one Stats as JSON (common/episodic/em_consolidate.h)

// Self calibration
// active_inference: docs/superpowers/plans/2026-10-23-sensor-calibration-agent.md. The sensor_calibration agent
// PROPOSES head-sensor mount corrections on its own node; robot_concept (sole writer of body->sensor RT edges)
// commits them. Correction convention = BODY-aligned axes (R = R_corr*R_nom, t = t_nom + t_corr).
REGISTER_TYPE(mount_proposal,         std::vector<float>,                             false)  // per sensor (helios,bpearl,zed,ricoh): 6 deltas (x y z roll pitch yaw) + 6x6 covariance row-major = 42 floats each
REGISTER_TYPE(mount_proposal_version, int,                                            false)  // bumps on every new proposal
REGISTER_TYPE(mount_proposal_ready,   bool,                                           false)  // proposal is ready for robot_concept to commit
REGISTER_TYPE(place_map_file,        std::reference_wrapper<const std::string>,          false)  // room recognition: path of the place map file the recogniser matches against
REGISTER_TYPE(recog_room_ids,        std::reference_wrapper<const std::vector<uint64_t>>, false)  // room recognition: candidate room ids, one per recogniser hypothesis
REGISTER_TYPE(recog_loglr,           std::reference_wrapper<const std::vector<float>>,    false)  // room recognition: per-candidate log likelihood ratio
REGISTER_TYPE(recog_mix,             std::reference_wrapper<const std::vector<float>>,    false)  // room recognition: per-candidate mixture weight
REGISTER_TYPE(recog_mix_n,           std::reference_wrapper<const std::vector<uint64_t>>, false)  // room recognition: per-candidate mixture sample count
REGISTER_TYPE(recog_posterior,       std::reference_wrapper<const std::vector<float>>,    false)  // room recognition: per-candidate posterior probability
REGISTER_TYPE(recall_pose_prior,     std::reference_wrapper<const std::vector<float>>,    false)  // room recognition: pose prior recalled from memory for the matched room
REGISTER_TYPE(recall_late,           bool,                                                false)  // room recognition: recall arrived after the recogniser had already committed

// ── THE HUMAN AT THE CHAT: claims and answers — registered 2026-11-12 ────────────────────────────────────────────
// active_inference: docs/superpowers/specs/2026-11-11-human-model-design.md. A claim is posted by language_agent
// on its own `chat_intention` node, ONLY after the person's yes (human_claim_*); ltom_agent records it in its
// HumanBook and answers on its `human_1` person node (human_claim_answer*). The chat clears the claim on seeing
// the answer whose stamp equals its claim's stamp.
REGISTER_TYPE(human_claim_kind,         std::reference_wrapper<const std::string>,        false)  // "name" | "owns" | "disowns"
REGISTER_TYPE(human_claim_value,        std::string,                                       false)  // the name, for kind name
REGISTER_TYPE(human_claim_uid,          std::uint64_t,                                     false)  // object_uid, for owns / disowns
REGISTER_TYPE(human_claim_words,        std::string,                                       false)  // the person's own words
REGISTER_TYPE(human_claim_stamp,        std::uint64_t,                                     false)  // unique per claim (ms); the answer echoes it
REGISTER_TYPE(human_claim_answer,       std::string,                                       false)  // "recorded" | "rejected: <reason>"
REGISTER_TYPE(human_claim_answer_stamp, std::uint64_t,                                     false)  // the claim stamp this answer is for
// Changed object (active_inference spec 2026-11-15-changed-object): a live object's identity link to a memory, LTOM's
// questions to the person, and the beliefs it learns from their answers.
REGISTER_TYPE(same_as_uid,          std::uint64_t,                                     false)  // recall uid this live object is believed to be (0 = none)
REGISTER_TYPE(same_as_prob,         float,                                             false)  // P(same) from identity_link; 1 = the owner confirmed
REGISTER_TYPE(left_spot_prob,       float,                                             false)  // P(the recalled object left its remembered spot)
REGISTER_TYPE(question_kind,        std::string,                                       false)  // "moved"
REGISTER_TYPE(question_live_uid,    std::uint64_t,                                     false)
REGISTER_TYPE(question_memory_uid,  std::uint64_t,                                     false)
REGISTER_TYPE(question_old_xy,      std::reference_wrapper<const std::vector<float>>,  false)  // room frame, m
REGISTER_TYPE(question_new_xy,      std::reference_wrapper<const std::vector<float>>,  false)
REGISTER_TYPE(question_room,        std::string,                                       false)  // room node name
REGISTER_TYPE(question_again,       bool,                                              false)  // the memory already holds a move
REGISTER_TYPE(question_stamp,       std::uint64_t,                                     false)  // ms when opened; the answer claim echoes it
REGISTER_TYPE(belief_yes,           int,                                               false)
REGISTER_TYPE(belief_no,            int,                                               false)
REGISTER_TYPE(belief_p_yes,         float,                                             false)  // fractional count of yes (a reading is a probability; negation spec 2026-11-16)
REGISTER_TYPE(belief_p_no,          float,                                             false)  // fractional count of no
REGISTER_TYPE(belief_evidence,      std::string,                                       false)  // one line per record: "YYYY-MM-DD HH:MM | yes|no | <words> | <object>"

#endif //DSR_ATTR_NAME_H
