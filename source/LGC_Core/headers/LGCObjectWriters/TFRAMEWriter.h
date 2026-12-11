/*
 * SPDX-FileCopyrightText: CERN
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#ifndef SU_FRAME_WRITER
#define SU_FRAME_WRITER

// LGC
#include <TALGCObjectWriter.h>
#include <TLGCData.h>

// Forward declarations for measurement types
struct TINCLYROM;
struct TROLLYROM;

/*!
	\ingroup LGCObjectWriters
	\brief Write the FRAME and its definition to an LGC output file, eventually also whole content of the frame (points and observations).

@{*/
class TFRAMEWriter : public TALGCObjectWriter
{
public:
	/// Constructor
	TFRAMEWriter(TAStreamFormatter &stream, const TLGCData *data);

	/// Destructor
	virtual ~TFRAMEWriter();

	///	Writes all information about frame, its definition, calculated parameters, points defined in this frame and results of all observation belonging to this frame.
	void writeFRAMEAll(TDataTreeIterator frameIt);

	/// Write frame for the simulations
	void writeFRAMESimu(TDataTreeIterator frameIt);

	///	Writes all reliability parameters of all observation belonging to this frame.
	void writeFRAMEAllReliability(TDataTreeIterator frameIt);

	/// Writes the frame header, with the column of the a priori sigmas if withPrior is TRUE.
	void writeFRAMEHeader(const std::string &name, const std::vector<int> &ID = std::vector<int>(), bool withPrior = false);

	/// Writes the frame definition, taking a adjustableHelmertTRansformation for reusability.
	/// priors: the a priori values and sigmas of the 7 frame parameters, or nullptr to write no a priori sigma column
	void writeFRAMEDefinition(const TAdjustableHelmertTransformation &frame, const TTreeEntry::TFramePrior *priors = nullptr);

	/*!
		\brief Writes all points defined in this frame.
		If it is a ROOT frame, write all points defined within whole project transformed in the ROOT.
	*/
	void writePoints(TDataTreeIterator frameIt);

private:
	/// Writes translation parameter related stuff
	void writeTranslationParameter(const TAdjustableHelmertTransformation &frameDef, int transl, const TTreeEntry::TFramePrior *prior = nullptr);
	/// Writes rotation parameter related stuff
	void writeRotationParameter(const TAdjustableHelmertTransformation &frameDef, int rot, const TTreeEntry::TFramePrior *prior = nullptr);
	/// Writes the a priori sigma of a frame parameter in the SPRIORI column, "-" if the parameter has none
	void writePriorSigma(TReal sigma, int precision);
	/// Writes header for point summary
	void writeResultsPtsHeader(const TSpatialStatus::ESpatialStatus status, const int ptNumber, bool isLocal);

	/// Write TSTSN reliability
	void writeTSTNReliability(TDataTreeIterator frameIt);
	/// Write CAM reliability
	void writeCAMReliability(TDataTreeIterator frameIt);
	/// Write EDM reliability
	void writeEDMReliability(TDataTreeIterator frameIt);
	/// Write LEVEL reliability
	void writeLEVELReliability(TDataTreeIterator frameIt);
	/// Write SCALE reliability
	void writeSCALEReliability(TDataTreeIterator frameIt);
	/// Write INCLY reliability
	void writeINCLYReliability(TDataTreeIterator frameIt);
	/// Write ROLLY reliability
	void writeROLLYReliability(TDataTreeIterator frameIt);

private:
	/// Common template helper for both INCLY and ROLLY reliability reports
	template<typename MeasurementContainer, typename HeaderFunc, typename DataFunc>
	void writeINCLReliabilityHelper(const MeasurementContainer &measurements, const char *sectionTitle, HeaderFunc writeHeaderFunc, DataFunc writeDataFunc);

public:
	/// Write HLSR reliability
	void writeHLSRReliability(TDataTreeIterator frameIt);
	/// Write WPSR reliability
	void writeWPSRReliability(TDataTreeIterator frameIt);

	/// Writes specific point
	void writeResultsPtsData(AdjPointIter pt, bool isLocal);
	/// Writes points of the same type
	void writePointType(const std::list<AdjPointIter> &lop, TDataTreeIterator frameIt, TSpatialStatus::ESpatialStatus type);

	/// write measurements summary in the rootOnly
	void writeMeasurementsSummaryRootOnly();
	/// write Histogramme summary in the rootOnly
	void writeHistogrammeRootOnly();

	/// Write sag adjustable element parameters and their connected pair tables.
	void writeSagAdjustable();

	/// WriteEllipsHeader
	void writeEllipsHeader();
	/// WriteEllipsoidHeader
	void writeEllipsoidHeader();
	/// WriteEllipsData
	void writeEllipsData(AdjPointIter &pt);
	/// WriteEllipsoidData
	void writeEllipsoidData(AdjPointIter &pt);

	/// Project data
	const TLGCData *fProjectData;

	// Lists of iterators to the point collection, separated into lists according to they type. Need to be written out to output according to the type.
	std::list<AdjPointIter> pointCALA;
	std::list<AdjPointIter> pointVXYZ;
	std::list<AdjPointIter> pointVXY;
	std::list<AdjPointIter> pointVXZ;
	std::list<AdjPointIter> pointVYZ;
	std::list<AdjPointIter> pointVZ;
	std::unordered_map<std::string, std::list<AdjPointIter>> fFrameToPoints;

	/// Initialise all observation summaries
	void initialiseAllObsSummaries();

	// all summaries
	std::list<const TLGCObsSummary *> allRADISummaries_, allPlrANGLSummaries_, allPlrZENDSummaries_, allPlrDISTSummaries_, allANGLSummaries_, allZENDSummaries_,
		allDISTSummaries_, allDHORSummaries_, allECTHSummaries_, allECDIRSummaries_, allDVERSummaries_, allUvdXSummaries_, allUvdYSummaries_, allUvdDSummaries_,
		allUvecXSummaries_, allUvecYSummaries_, allUvUSummaries_, allUvVSummaries_, allDSPTSummaries_, allDLEVSummaries_, allDlevDHORSummaries_, allORIESummaries_,
		allECHOSummaries_, allECVESummaries_, allECSPSummaries_, allINCLYSummaries_, allROLLYSummaries_, allECWSSummaries_, allEcwiXSummaries_, allEcwiZSummaries_,
		allObsxyzXSummaries_, allObsxyzYSummaries_, allObsxyzZSummaries_;
};

#endif // SU_FRAME_WRITER
