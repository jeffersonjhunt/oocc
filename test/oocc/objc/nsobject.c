/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc#188: nsobject.m's twin for the host's build: Vehicle's, Wheels's, Car's and Racer's methods as C functions by
** the names the front end gives them, their records as C data (host.c's tables list them), and its checks, each send
** a call through objc_msg_lookup (ns.h's SEND), a super send a call of the superclass's function. */

#include <stdio.h>
#include "objctest.h"
#include "ns.h"

id _i_NSObject_init (id self, SEL _cmd);        /* foundation.c's */

struct vehicle_layout {
    Class isa;
    unsigned retainCount;
    int made;
};
struct car_layout {
    struct vehicle_layout vehicle;
    int doors;
};

id _i_Vehicle_init (id self, SEL _cmd)
{
    self = _i_NSObject_init (self, _cmd);
    ((struct vehicle_layout *) self)->made = 1;
    return self;
}
int _i_Vehicle_made (id self, SEL _cmd) { (void) _cmd; return ((struct vehicle_layout *) self)->made; }
id _i_Vehicle_me (id self, SEL _cmd) { (void) _cmd; return self; }
id _i_Vehicle_echo_C (id self, SEL _cmd, id o) { (void) self; (void) _cmd; return o; }
int _i_Vehicle_Wheels_wheels (id self, SEL _cmd) { (void) self; (void) _cmd; return 4; }
id _i_Car_init (id self, SEL _cmd)
{
    self = _i_Vehicle_init (self, _cmd);
    ((struct car_layout *) self)->doors = 4;
    return self;
}
int _i_Car_doors (id self, SEL _cmd) { (void) _cmd; return ((struct car_layout *) self)->doors; }

extern const struct objc_class NSObjectMeta, NSObject;
extern const struct objc_class VehicleMeta, Vehicle, CarMeta, Car, RacerMeta, Racer;
static struct objc_class_state vehiclestate = { 0, &Vehicle, 0 };
static struct objc_class_state carstate = { 0, &Car, 0 };
static struct objc_class_state racerstate = { 0, &Racer, 0 };
static struct objc_category_state wheelsstate;

static const struct objc_method vehicleim[] = {
    { SEL_init, (IMP) _i_Vehicle_init }, { SEL_made, (IMP) _i_Vehicle_made }, { SEL_me, (IMP) _i_Vehicle_me },
    { SEL_echo_C, (IMP) _i_Vehicle_echo_C }
};
static const struct objc_method wheelsim[] = { { SEL_wheels, (IMP) _i_Vehicle_Wheels_wheels } };
static const struct objc_method carim[] = { { SEL_init, (IMP) _i_Car_init }, { SEL_doors, (IMP) _i_Car_doors } };

static const SEL movablem[] = { SEL_made };
static const struct objc_protocol Movable = { Nil, "Movable", 0, 0, movablem, 1, 0, 0, 0, 0, 0, 0, 42, 0 };
static const Proto vehicleprotos[] = { &Movable };

const struct objc_class VehicleMeta = { &NSObjectMeta, &NSObjectMeta, "Vehicle", 0, 0, 0, &vehiclestate, 0, 0 };
const struct objc_class Vehicle = {
    &VehicleMeta, &NSObject, "Vehicle", vehicleim, 4, sizeof (struct vehicle_layout), &vehiclestate, vehicleprotos, 1
};
const struct objc_class CarMeta = { &NSObjectMeta, &VehicleMeta, "Car", 0, 0, 0, &carstate, 0, 0 };
const struct objc_class Car = { &CarMeta, &Vehicle, "Car", carim, 2, sizeof (struct car_layout), &carstate, 0, 0 };
const struct objc_class RacerMeta = { &NSObjectMeta, &CarMeta, "Racer", 0, 0, 0, &racerstate, 0, 0 };
const struct objc_class Racer = { &RacerMeta, &Car, "Racer", 0, 0, sizeof (struct car_layout), &racerstate, 0, 0 };
const struct objc_category Vehicle_Wheels = { &Vehicle, "Wheels", wheelsim, 1, 0, 0, &wheelsstate, 0, 0 };

void nsobject (void)
{
    Class R = &Racer, CC = &Car, V = &Vehicle, N = &NSObject;
    id r = SEND (id, R, new);
    id c = SEND (id, CC, alloc);

    c = SEND (id, c, init);

    check (123, SEND (Class, r, class) == SEND (Class, R, class) && SEND (Class, R, class) == objc_getClass ("Racer"),
           1);
    check (124, SEND (int, r, doors) * 10 + SEND (int, r, made), 41);
    check (125, SEND (Class, r, superclass) == CC && SEND (Class, R, superclass) == CC &&
                SEND (Class, N, superclass) == Nil, 1);
    check (126, SEND1 (BOOL, r, isKindOfClass_C, Class, V) * 1000 + SEND1 (BOOL, r, isKindOfClass_C, Class, N) * 100 +
                SEND1 (BOOL, c, isKindOfClass_C, Class, R) * 10 + SEND1 (BOOL, r, isKindOfClass_C, Class, R), 1101);
    check (127, SEND1 (BOOL, r, isMemberOfClass_C, Class, R) * 10 + SEND1 (BOOL, r, isMemberOfClass_C, Class, CC), 10);
    check (128, SEND1 (BOOL, r, respondsToSelector_C, SEL, SEL_doors) * 1000 +
                SEND1 (BOOL, r, respondsToSelector_C, SEL, SEL_made) * 100 +
                SEND1 (BOOL, r, respondsToSelector_C, SEL, SEL_wheels) * 10 +
                SEND1 (BOOL, r, respondsToSelector_C, SEL, SEL_twice_C), 1110);
    check (129, SEND1 (BOOL, r, conformsToProtocol_C, Proto, &Movable) * 100 +
                SEND1 (BOOL, r, conformsToProtocol_C, Proto, RootProtocol) * 10 +
                SEND1 (BOOL, R, conformsToProtocol_C, Proto, &Movable), 101);
    check (130, SEND1 (id, r, performSelector_C, SEL, SEL_me) == r &&
                ((id (*) (id, SEL, SEL, id)) objc_msg_lookup (r, SEL_performSelector_CwithObject_C)) (
                    r, SEL_performSelector_CwithObject_C, SEL_echo_C, c) == c, 1);
    check (131, SEND1 (BOOL, r, isEqual_C, id, r) * 100 + SEND1 (BOOL, r, isEqual_C, id, c) * 10 +
                (SEND (unsigned, r, hash) == SEND (unsigned, r, hash)), 101);
    check (132, SEND1 (BOOL, R, respondsToSelector_C, SEL, SEL_new) * 100 +
                SEND1 (BOOL, R, respondsToSelector_C, SEL, SEL_doors) * 10 + SEND1 (BOOL, R, isKindOfClass_C, Class, N),
           101);
    SEND (void, r, release);
    SEND (void, c, release);
}
