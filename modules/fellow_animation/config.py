def can_build(env, platform):
    # Character animation (motion matching, traversal); disabled together with 3D.
    return not env["disable_3d"]


def configure(env):
    pass


def get_doc_classes():
    return [
        "FellowFaceAnimator",
        "FellowFootLock3D",
        "FellowFootPlacement3D",
        "FellowHeadMotion3D",
        "FellowInertializer3D",
        "FellowJointLimits3D",
        "FellowLadder3D",
        "FellowMotionDatabase",
        "FellowMotionMatcher3D",
        "FellowMotionWarp3D",
        "FellowPhysicalAnimation3D",
        "FellowTraversal3D",
        "FellowTraversalPose3D",
    ]


def get_doc_path():
    return "doc_classes"
