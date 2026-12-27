/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc#187: proto.m's protocols, declared for it and for sub.m, which writes a second copy of Polygon's record:
** Shape, with an instance method; Polygon, which adopts Shape, with a required instance method (a long argument and a
** long result) and class method, and an optional one of each; and Named, which proto.m's category adopts. */

@protocol Shape
- (int) sides;
@end

@protocol Polygon <Shape>
- (long) area: (long) k;
+ (int) corners;
@optional
- (int) label;
+ (int) family;
@end

@protocol Named
- (int) tag;
@end
