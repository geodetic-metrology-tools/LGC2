/*
 * SPDX-FileCopyrightText: CERN
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#ifndef LGC2_TTREE_ENTRY_H
#define LGC2_TTREE_ENTRY_H

#if USE_SERIALIZER
#	include <Serializer.hpp>
#endif // USE_SERIALIZER

#include <algorithm>
#include <array>

// SURVEYLIB
#include <TAdjustableHelmertTransformation.h>
// LGC
#include <TMeasurements.h>

/**
\ingroup LGCProjectData

Each node of a tree is a collection of measurements,
and addditional local frame.

The frames, points, scalars, angles, lines and planes
are created and stored in a global collection to ensure their
uniqueness and have a possibility to use objects that have not been declared yet.
Every point stored in the collection keeps an iterator to the node, where was defined.

Only the measurements are kept directly in the tree nodes since they are really unique
to each level of the tree.
*/
#if USE_SERIALIZER
struct TTreeEntry : public Serializable
#else
struct TTreeEntry
#endif // USE_SERIALIZER
{
	/// Unique ID of a tree node.
	std::vector<int> ID;
	/// Vector of the framenames describing the branch from the current frame up to the ROOT frame.
	std::vector<std::string> branch;
	/// Returns TRUE if the node is a ROOT node
	bool isROOTNode() const { return frame.getName() == "ROOT"; }

	/// There is exactly one transformation that led to this node.
	TAdjustableHelmertTransformation frame;

	/// Whole collection of measurements per node.
	TMeasurements measurements;

	/// If non-empty, this frame has a DEFORM tag with the given sag element name.
	std::string deformSagElementName;
	int deformLine = -1; ///< Input file line of the DEFORM tag (-1 = none)

	/// Frame parameters in the order TX, TY, TZ, RX, RY, RZ, SCL
	static constexpr int kNumFrameParams = 7;
	/// Names of the a priori sigma options of the frame parameters (STX, ..., SSCL), in the order of the frame parameters
	static constexpr const char *framePriorNames[kNumFrameParams] = {"STX", "STY", "STZ", "SRX", "SRY", "SRZ", "SSCL"};

	/// A priori value and sigma of a frame parameter: the parameter is observed with this value and sigma
#if USE_SERIALIZER
	struct TFramePrior : public Serializable
#else
	struct TFramePrior
#endif // USE_SERIALIZER
	{
		TReal value = 0.0; ///< a priori value [m, rad or unitless], the input value of the frame, which a simulation simulates
		TReal sigma = 0.0; ///< a priori sigma [m, rad or unitless], zero if none
		int obsIndex = -1; ///< observation index of the a priori value, -1 if none

#if USE_SERIALIZER
		// Inherited via Serializable
		virtual void serialize(ObjectSerializer &obj) const override
		{
			obj.addProperty("value", value);
			obj.addProperty("sigma", sigma);
			obj.addProperty("obsIndex", obsIndex);
		}
#endif // USE_SERIALIZER
	};
	/// A priori values and sigmas of the frame parameters, in the order TX, TY, TZ, RX, RY, RZ, SCL
	std::array<TFramePrior, kNumFrameParams> framePriors{};
	int frameLine = -1; ///< Input file line of the *FRAME definition (-1 = ROOT)

	/// TRUE if at least one frame parameter has an a priori sigma
	bool hasFramePrior() const
	{
		return std::any_of(framePriors.begin(), framePriors.end(), [](const TFramePrior &p) { return p.sigma > 0.0; });
	}

	explicit TTreeEntry() :
		measurements(TMeasurements()), frame(std::bitset<3>(std::string("111")), std::bitset<3>(std::string("111")), std::bitset<1>(1), "ROOT") /*ROOT node*/
	{
	}

	~TTreeEntry() {}

#if USE_SERIALIZER
	// Inherited via Serializable
	virtual void serialize(ObjectSerializer &obj) const override
	{
		obj.addProperty("ID", ID);
		obj.addProperty("branch", branch);
		obj.addProperty("frame", frame);
		obj.addProperty("measurements", measurements);
		if (hasFramePrior())
			obj.addProperty("framePriors", framePriors);
	}
#endif
};

#endif // LGC2_TTREE_ENTRY_H
