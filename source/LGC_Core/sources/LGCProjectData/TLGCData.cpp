// SPDX-FileCopyrightText: CERN
//
// SPDX-License-Identifier: GPL-3.0-or-later

#include <algorithm>
#include <map>
#include <stdexcept>
#include <string>
#include <vector>

#include <TCovarianceProvider.h>
#include <TLGCData.h>

namespace
{
/// Looks up the entry (r, c) of the stored matrix Q, false if its pattern does not hold it
bool storedEntry(const TSparseMatrix &Q, int r, int c, double &value)
{
	const auto *inner = Q.innerIndexPtr();
	const auto *begin = inner + Q.outerIndexPtr()[c];
	const auto *end = Q.innerNonZeroPtr() ? begin + Q.innerNonZeroPtr()[c] : inner + Q.outerIndexPtr()[c + 1];
	const auto *found = std::lower_bound(begin, end, r);
	if (found == end || *found != r)
		return false;
	value = Q.valuePtr()[found - inner];
	return true;
}

/// True if the stored matrix Q has an entry (r, c) for every pair of unknowns that J depends on
bool storedPatternCovers(const TSparseMatrix &Q, const TSparseMatrix &J)
{
	std::vector<int> unknowns;
	for (int col = 0; col < J.outerSize(); ++col)
		for (TSparseMatrix::InnerIterator it(J, col); it; ++it)
			if (it.value() != 0.0)
			{
				unknowns.push_back(col);
				break;
			}

	const auto *outer = Q.outerIndexPtr();
	const auto *inner = Q.innerIndexPtr();
	const auto *nonZeros = Q.innerNonZeroPtr();
	for (int c : unknowns)
	{
		const auto *begin = inner + outer[c];
		const auto *end = nonZeros ? begin + nonZeros[c] : inner + outer[c + 1];
		for (int r : unknowns)
			if (!std::binary_search(begin, end, r))
				return false;
	}
	return true;
}
} // namespace

TLGCData::TLGCData() : fileLogger(std::make_shared<TFileLogger>()), fUEOIndices({0, 0, 0, 0})
{
	fLSRelatedInfo.fNumberOfLSIterations = 0;
	setDefaultValues();
	config.referential = TRefSystemFactory::ERefFrame::kNotInGraph;
	config.geoid = TRefSystemFactory::EGeoid::kNoGeoid;

	// Create an empty root node
	tree.insert(tree.begin(), TDataSPtr(new TTreeEntry()));

	// This is the current node of the tree
	pos = tree.begin();
	auto &n(getCurrentNode());

	// ROOT frame of the tree
	n.ID = std::vector<int>(1);
	n.ID[0] = 1;
	n.branch = {"ROOT"};
	n.frame.setName("ROOT");

	// covar Matrix
	fCovMat = new TSparseMatrix;
}

TLGCData::~TLGCData()
{
	// should be done in addition to default destructor
	delete fCovMat;
	fCovMat = nullptr;
}

TDataTreeIterator TLGCData::findNode(const std::string &frameName) const
{
	for (auto it(getTree().begin()); it != getTree().end(); ++it)
	{
		if (it.node->data.get()->frame.getName() == frameName)
			return it;
	}
	return getTree().end();
}

bool TLGCData::doesFrameExist(const std::string &frameName) const
{
	return findNode(frameName) != getTree().end();
}

TDataTreeIterator TLGCData::locateNode(std::string frameName) const
{
	auto currentNodeIter = findNode(frameName);
	if (currentNodeIter == getTree().end())
		throw std::runtime_error("Frame " + frameName + " not found");

	return currentNodeIter;
}

TTreeEntry &TLGCData::addChild(TAdjustableHelmertTransformation *transfo)
{
	pos = tree.append_child(pos, TDataSPtr(new TTreeEntry()));
	auto &n(getCurrentNode());
	n.frame = *transfo;
	// Assign unique ID to the node
	int depth = tree.depth(pos);
	int nOfSiblings = tree.number_of_siblings(pos);
	n.ID = std::vector<int>(depth + 1);
	tree_node_<TDataSPtr> *posNode = pos.node;
	TDataTreeIterator parent = TDataTree::parent(pos);

	n.branch = std::vector<std::string>(depth + 1);
	n.branch[depth] = posNode->data.get()->frame.getName();
	for (int i = 0; i < depth; i++)
	{
		n.ID[i] = parent.node->data->ID[i];
		n.branch[depth - i - 1] = posNode->parent->data.get()->frame.getName();
		posNode = posNode->parent;
	}
	n.ID[depth] = nOfSiblings + 1;

	return n;
}

void TLGCData::setChiS0Limits(TReal chiLo, TReal chiUp)
{
	fLSRelatedInfo.fChiLoLimit = chiLo;
	fLSRelatedInfo.fChiUpLimit = chiUp;
}

///////////////////////////////////////////////////////////////////
// increment the number of read points for the corresponding status
///////////////////////////////////////////////////////////////////
void TLGCData::addToPointNum(TSpatialStatus::ESpatialStatus status)
{
	switch (status)
	{
	case TSpatialStatus::kCala:
		fPointInfo.fNumCala++;
		break;
	case TSpatialStatus::kVx:
		fPointInfo.fNumVx++;
		break;
	case TSpatialStatus::kVy:
		fPointInfo.fNumVy++;
		break;
	case TSpatialStatus::kVz:
		fPointInfo.fNumVz++;
		break;
	case TSpatialStatus::kVxy:
		fPointInfo.fNumVxy++;
		break;
	case TSpatialStatus::kVxz:
		fPointInfo.fNumVxz++;
		break;
	case TSpatialStatus::kVyz:
		fPointInfo.fNumVyz++;
		break;
	case TSpatialStatus::kVxyz:
		fPointInfo.fNumVxyz++;
		break;
	}
}

////////////////////////////////////////////////////////////////
// return the number of read points for the corresponding status
////////////////////////////////////////////////////////////////
int TLGCData::getPointsDimension(TSpatialStatus::ESpatialStatus status) const
{
	switch (status)
	{
	case TSpatialStatus::kCala:
		return fPointInfo.fNumCala;
	case TSpatialStatus::kVx:
		return fPointInfo.fNumVx;
	case TSpatialStatus::kVy:
		return fPointInfo.fNumVy;
	case TSpatialStatus::kVz:
		return fPointInfo.fNumVz;
	case TSpatialStatus::kVxy:
		return fPointInfo.fNumVxy;
	case TSpatialStatus::kVxz:
		return fPointInfo.fNumVxz;
	case TSpatialStatus::kVyz:
		return fPointInfo.fNumVyz;
	case TSpatialStatus::kVxyz:
		return fPointInfo.fNumVxyz;
	default:
		return 0;
	}
}

void TLGCData::addToMeasurementNum(TMeasurementsGlobal::EMeasurementType type)
{
	switch (type)
	{
	case TMeasurementsGlobal::kANGL:
		fMeasInfo.fNumANGL++;
		break;
	case TMeasurementsGlobal::kZEND:
		fMeasInfo.fNumZEND++;
		break;
	case TMeasurementsGlobal::kDHOR:
		fMeasInfo.fNumDHOR++;
		break;
	case TMeasurementsGlobal::kDIST:
		fMeasInfo.fNumDIST++;
		break;
	case TMeasurementsGlobal::kPLR3D:
		fMeasInfo.fNumPLR3D++;
		break;
	case TMeasurementsGlobal::kECTH:
		fMeasInfo.fNumECTH++;
		break;
	case TMeasurementsGlobal::kECDIR:
		fMeasInfo.fNumECDIR++;
		break;
	case TMeasurementsGlobal::kDLEV:
		fMeasInfo.fNumDLEV++;
		break;
	case TMeasurementsGlobal::kDLEVDHOR:
		fMeasInfo.fNumDLEVDHOR++;
		break;
	case TMeasurementsGlobal::kDVER:
		fMeasInfo.fNumDVER++;
		break;
	case TMeasurementsGlobal::kDSPT:
		fMeasInfo.fNumDSPT++;
		break;
	case TMeasurementsGlobal::kUVEC:
		fMeasInfo.fNumUVEC++;
		break;
	case TMeasurementsGlobal::kUVD:
		fMeasInfo.fNumUVD++;
		break;
	case TMeasurementsGlobal::kECHO:
		fMeasInfo.fNumECHO++;
		break;
	case TMeasurementsGlobal::kECSP:
		fMeasInfo.fNumECSP++;
		break;
	case TMeasurementsGlobal::kECVE:
		fMeasInfo.fNumECVE++;
		break;
	case TMeasurementsGlobal::kORIE:
		fMeasInfo.fNumORIE++;
		break;
	case TMeasurementsGlobal::kPDOR:
		fMeasInfo.fNumPDOR++;
		break;
	case TMeasurementsGlobal::kRADI:
		fMeasInfo.fNumRADI++;
		break;
	case TMeasurementsGlobal::kOBSXYZ:
		fMeasInfo.fNumOBSXYZ++;
		break;
	case TMeasurementsGlobal::kINCLY:
		fMeasInfo.fNumINCLY++;
		break;
	case TMeasurementsGlobal::kROLLY:
		fMeasInfo.fNumROLLY++;
		break;
	case TMeasurementsGlobal::kECWS:
		fMeasInfo.fNumECWS++;
		break;
	case TMeasurementsGlobal::kECWI:
		fMeasInfo.fNumECWI++;
		break;
	}
}

int TLGCData::getMeasurementDimension(TMeasurementsGlobal::EMeasurementType type) const
{
	switch (type)
	{
	case TMeasurementsGlobal::kANGL:
		return fMeasInfo.fNumANGL;
	case TMeasurementsGlobal::kZEND:
		return fMeasInfo.fNumZEND;
	case TMeasurementsGlobal::kDIST:
		return fMeasInfo.fNumDIST;
	case TMeasurementsGlobal::kPLR3D:
		return fMeasInfo.fNumPLR3D;
	case TMeasurementsGlobal::kDHOR:
		return fMeasInfo.fNumDHOR;
	case TMeasurementsGlobal::kDSPT:
		return fMeasInfo.fNumDSPT;
	case TMeasurementsGlobal::kECTH:
		return fMeasInfo.fNumECTH;
	case TMeasurementsGlobal::kECDIR:
		return fMeasInfo.fNumECDIR;
	case TMeasurementsGlobal::kDLEV:
		return fMeasInfo.fNumDLEV;
	case TMeasurementsGlobal::kDLEVDHOR:
		return fMeasInfo.fNumDLEVDHOR;
	case TMeasurementsGlobal::kDVER:
		return fMeasInfo.fNumDVER;
	case TMeasurementsGlobal::kUVEC:
		return fMeasInfo.fNumUVEC;
	case TMeasurementsGlobal::kUVD:
		return fMeasInfo.fNumUVD;
	case TMeasurementsGlobal::kECHO:
		return fMeasInfo.fNumECHO;
	case TMeasurementsGlobal::kECSP:
		return fMeasInfo.fNumECSP;
	case TMeasurementsGlobal::kECVE:
		return fMeasInfo.fNumECVE;
	case TMeasurementsGlobal::kORIE:
		return fMeasInfo.fNumORIE;
	case TMeasurementsGlobal::kRADI:
		return fMeasInfo.fNumRADI;
	case TMeasurementsGlobal::kOBSXYZ:
		return fMeasInfo.fNumOBSXYZ;
	case TMeasurementsGlobal::kINCLY:
		return fMeasInfo.fNumINCLY;
	case TMeasurementsGlobal::kROLLY:
		return fMeasInfo.fNumROLLY;
	case TMeasurementsGlobal::kECWS:
		return fMeasInfo.fNumECWS;
	case TMeasurementsGlobal::kECWI:
		return fMeasInfo.fNumECWI;
	default:
		return 0;
	}
}

void TLGCData::setDefaultValues()
{
	fPointInfo.fNumCala = 0;
	fPointInfo.fNumVx = 0;
	fPointInfo.fNumVy = 0;
	fPointInfo.fNumVz = 0;
	fPointInfo.fNumVxy = 0;
	fPointInfo.fNumVxz = 0;
	fPointInfo.fNumVyz = 0;
	fPointInfo.fNumVxyz = 0;

	fMeasInfo.fNumANGL = 0;
	fMeasInfo.fNumDIST = 0;
	fMeasInfo.fNumDLEV = 0;
	fMeasInfo.fNumDLEVDHOR = 0;
	fMeasInfo.fNumPLR3D = 0;
	fMeasInfo.fNumZEND = 0;
	fMeasInfo.fNumDHOR = 0;
	fMeasInfo.fNumDVER = 0;
	fMeasInfo.fNumECTH = 0;
	fMeasInfo.fNumECDIR = 0;
	fMeasInfo.fNumDSPT = 0;
	fMeasInfo.fNumUVEC = 0;
	fMeasInfo.fNumUVD = 0;
	fMeasInfo.fNumECHO = 0;
	fMeasInfo.fNumECSP = 0;
	fMeasInfo.fNumECVE = 0;
	fMeasInfo.fNumORIE = 0;
	fMeasInfo.fNumPDOR = 0;
	fMeasInfo.fNumRADI = 0;
	fMeasInfo.fNumOBSXYZ = 0;
	fMeasInfo.fNumINCLY = 0;
	fMeasInfo.fNumROLLY = 0;
	fMeasInfo.fNumECWS = 0;
	fMeasInfo.fNumECWI = 0;
}

const TSparseMatrix *TLGCData::getCovMatByConst() const noexcept
{
	return fCovMat;
}

TDenseMatrix TLGCData::propagateCovariance(const TSparseMatrix &J) const
{
	if (J.cols() != fCovMat->cols() || fCovMat->rows() != fCovMat->cols())
		throw std::logic_error("Covariance propagation: " + std::to_string(J.cols()) + " unknowns given, the covariance matrix is " + std::to_string(fCovMat->rows())
			+ " x " + std::to_string(fCovMat->cols()) + ".");
	if (fCovarProvider && !storedPatternCovers(*fCovMat, J))
		return fCovarProvider->propagate(J);
	// Q * J^T (both column-major) visits only the columns of Q where J has non-zeros
	const TSparseMatrix Jt = J.transpose();
	return TDenseMatrix(J * (*fCovMat * Jt));
}

std::vector<TDenseMatrix> TLGCData::propagateCovarianceBlocks(const TSparseMatrix &J, int blockSize) const
{
	if (J.cols() != fCovMat->cols() || fCovMat->rows() != fCovMat->cols())
		throw std::logic_error("Covariance propagation: " + std::to_string(J.cols()) + " unknowns given, the covariance matrix is " + std::to_string(fCovMat->rows())
			+ " x " + std::to_string(fCovMat->cols()) + ".");
	if (blockSize <= 0 || J.rows() % blockSize != 0)
		throw std::logic_error("Covariance propagation: the " + std::to_string(J.rows()) + " rows of J are not a multiple of the block size " + std::to_string(blockSize) + ".");

	typedef Eigen::SparseMatrix<double, Eigen::RowMajor> TRowMajorSparse;
	const TRowMajorSparse Jr = J;
	const int nbBlocks = static_cast<int>(J.rows()) / blockSize;
	std::vector<TDenseMatrix> blocks(nbBlocks);
	std::vector<int> providerBlocks;
	std::vector<Eigen::Triplet<double>> providerRows;
	for (int i = 0; i < nbBlocks; ++i)
	{
		// J_i * Qxx * J_i^T entry by entry from the stored covariance matrix
		bool covered = true;
		TDenseMatrix C = TDenseMatrix::Zero(blockSize, blockSize);
		for (int a = 0; a < blockSize; ++a)
			for (int b = 0; b < blockSize; ++b)
				for (TRowMajorSparse::InnerIterator itA(Jr, i * blockSize + a); itA; ++itA)
					for (TRowMajorSparse::InnerIterator itB(Jr, i * blockSize + b); itB; ++itB)
					{
						double q = 0.0;
						if (itA.value() != 0.0 && itB.value() != 0.0 && !storedEntry(*fCovMat, static_cast<int>(itA.col()), static_cast<int>(itB.col()), q))
							covered = false;
						C(a, b) += itA.value() * q * itB.value();
					}
		if (covered || !fCovarProvider)
		{
			blocks[i] = C;
			continue;
		}
		for (int k = 0; k < blockSize; ++k)
			for (TRowMajorSparse::InnerIterator it(Jr, i * blockSize + k); it; ++it)
				providerRows.emplace_back(static_cast<int>(providerBlocks.size()) * blockSize + k, static_cast<int>(it.col()), it.value());
		providerBlocks.push_back(i);
	}

	if (!providerBlocks.empty())
	{
		TSparseMatrix Jp(static_cast<int>(providerBlocks.size()) * blockSize, J.cols());
		Jp.setFromTriplets(providerRows.begin(), providerRows.end());
		const auto solved = fCovarProvider->propagateBlocks(Jp, blockSize);
		for (size_t k = 0; k < providerBlocks.size(); ++k)
			blocks[providerBlocks[k]] = solved[k];
	}
	return blocks;
}

void TLGCData::reInitForSIMU()
{
	for (auto &point : points)
		point.reInitialise();

	for (auto &plane : planes)
		plane.reInitialise();

	for (auto &angle : angles)
		angle.reInitialise();

	for (auto &length : lengths)
		length.reInitialise();

	for (auto &line : lines)
		line.reInitialise();

	for (auto &sag : sags)
		sag.reInitialise();

	for (auto nodeIt(tree.begin()); nodeIt != tree.end(); ++nodeIt)
		nodeIt->get()->frame.reInitialise();

	/*Eventually also all the statistics but they will be rewritten anyway, so it seems not to be necessary*/
}

std::shared_ptr<TLGCData> TLGCData::clone() const
{
	auto d = std::make_shared<TLGCData>();

	d->islgc1 = islgc1;

	// Copy adjustable objects collections:
	d->points = points;
	d->lines = lines;
	d->sags = sags;
	d->planes = planes;
	d->angles = angles;
	d->lengths = lengths;

	// Copy tree and reset position:
	copyTree(this, d.get());
	d->pos = d->tree.begin();

	// Reset the frameTreePositions in LGCAdjustablePoints and
	// move the pointers to correct objects in lines and planes:
	updateAdjustableObjectsPointers(d.get());

	// Copy configuration:
	d->config = config;
	d->fUEOIndices = fUEOIndices;
	d->fLSRelatedInfo = fLSRelatedInfo;
	d->fPointInfo = fPointInfo;
	d->fMeasInfo = fMeasInfo;

	// Copy instruments:
	copyInstruments(this, d.get());

	// Copy filelogger:
	d->fileLogger = fileLogger;

	// Copy statistics:
	d->stat = stat;
	d->fCovMat = fCovMat;
	d->fCovarProvider = fCovarProvider;

	// Copy relative errors:
	d->fRelErrors = fRelErrors;

	// Copy comments
	d->comments = comments;

	return d;
}

void TLGCData::copyTree(TLGCData const *const src, TLGCData *tgt)
{
	// Copy the tree structure/form:
	tgt->tree = src->tree;

	// Loop the tree in order to create a deep copy of each node
	// (NB. Iterator needed for the OBSXYZ measurement)
	for (auto tree_iter = tgt->tree.begin(); tree_iter != tgt->tree.end(); ++tree_iter)
	{
		auto &entry = *tree_iter;

		// First replace the contents of the node:
		entry.reset(new TTreeEntry(*entry));

		// Necessary to manage all measurements separately thanks to pointers and references

		// TSTN
		for (auto &tstn : entry->measurements.fTSTN)
		{
			// Replace the tstn:
			tstn.reset(new TTSTN(*tstn));

			// Reset the pointers to point to objects in the target core:
			tstn->instrumentPos = &tgt->points.getObject(tstn->instrumentPos->getName());

			if (tstn->instrumentHeightAdjustable)
				tstn->instrumentHeightAdjustable = &tgt->lengths.getObject(tstn->instrumentHeightAdjustable->getName());

			if (tstn->rotX)
				tstn->rotX = &tgt->angles.getObject(tstn->rotX->getName());

			if (tstn->rotY)
				tstn->rotY = &tgt->angles.getObject(tstn->rotY->getName());

			for (auto &plrTgt : tstn->instrument.targets)
				if (plrTgt.second->distCorrectionAdjustable)
					plrTgt.second->distCorrectionAdjustable = &tgt->lengths.getObject(plrTgt.second->distCorrectionAdjustable->getName());

			// TSTN::ROM
			for (auto &rom : tstn->roms)
			{
				// Replace the rom:
				rom.reset(new TTSTN::TROM(*rom));

				// Reset the pointers:
				if (rom->v0)
					rom->v0 = &tgt->angles.getObject(rom->v0->getName());

				// Measurements in this rom

				// PLR3D
				for (auto &meas : rom->measPLR3D)
				{
					if (meas.targetPos)
						meas.targetPos = &tgt->points.getObject(meas.targetPos->getName());

					if (meas.target.distCorrectionAdjustable)
						meas.target.distCorrectionAdjustable = &tgt->lengths.getObject(meas.target.distCorrectionAdjustable->getName());
				}

				// ANGL
				for (auto &meas : rom->measANGL)
				{
					if (meas.targetPos)
						meas.targetPos = &tgt->points.getObject(meas.targetPos->getName());

					if (meas.target.distCorrectionAdjustable)
						meas.target.distCorrectionAdjustable = &tgt->lengths.getObject(meas.target.distCorrectionAdjustable->getName());
				}

				// ZEND
				for (auto &meas : rom->measZEND)
				{
					if (meas.targetPos)
						meas.targetPos = &tgt->points.getObject(meas.targetPos->getName());

					if (meas.target.distCorrectionAdjustable)
						meas.target.distCorrectionAdjustable = &tgt->lengths.getObject(meas.target.distCorrectionAdjustable->getName());
				}

				// DIST
				for (auto &meas : rom->measDIST)
				{
					if (meas.targetPos)
						meas.targetPos = &tgt->points.getObject(meas.targetPos->getName());

					if (meas.target.distCorrectionAdjustable)
						meas.target.distCorrectionAdjustable = &tgt->lengths.getObject(meas.target.distCorrectionAdjustable->getName());
				}

				// DHOR
				for (auto &meas : rom->measDHOR)
				{
					if (meas.targetPos)
						meas.targetPos = &tgt->points.getObject(meas.targetPos->getName());

					if (meas.target.distCorrectionAdjustable)
						meas.target.distCorrectionAdjustable = &tgt->lengths.getObject(meas.target.distCorrectionAdjustable->getName());
				}

				// ECTH
				for (auto &meas : rom->measECTH)
					if (meas.targetPos)
						meas.targetPos = &tgt->points.getObject(meas.targetPos->getName());

				// ECDIR
				for (auto &meas : rom->measECDIR)
					if (meas.targetPos)
						meas.targetPos = &tgt->points.getObject(meas.targetPos->getName());
			}
		}

		// CAM
		for (auto &cam : entry->measurements.fCAM)
		{
			// Reset the pointers to point to objects in the target core:
			cam.instrumentPos = &tgt->points.getObject(cam.instrumentPos->getName());

			// UVD
			for (auto &meas : cam.measUVD)
				if (meas.targetPos)
					meas.targetPos = &tgt->points.getObject(meas.targetPos->getName());

			// UVEC
			for (auto &meas : cam.measUVEC)
				if (meas.targetPos)
					meas.targetPos = &tgt->points.getObject(meas.targetPos->getName());
		}

		// EDM
		for (auto &edm : entry->measurements.fEDM)
		{
			// Reset the pointers to point to objects in the target core:
			edm.instrumentPos = &tgt->points.getObject(edm.instrumentPos->getName());

			for (auto &edmTgt : edm.instrument.targets)
				if (edmTgt.second->distCorrectionAdjustable)
					edmTgt.second->distCorrectionAdjustable = &tgt->lengths.getObject(edmTgt.second->distCorrectionAdjustable->getName());

			// DSPT
			for (auto &meas : edm.measDSPT)
			{
				if (meas.targetPos)
					meas.targetPos = &tgt->points.getObject(meas.targetPos->getName());

				if (meas.target.distCorrectionAdjustable)
					meas.target.distCorrectionAdjustable = &tgt->lengths.getObject(meas.target.distCorrectionAdjustable->getName());
			}
		}

		// LEVEL
		for (auto &level : entry->measurements.fLEVEL)
		{
			// Reset the pointers to point to objects in the target core:
			if (level.fRefPt)
				level.fRefPt = &tgt->points.getObject(level.fRefPt->getName());

			if (level.fMeasuredPlane)
				level.fMeasuredPlane = &tgt->planes.getObject(level.fMeasuredPlane->getName());

			if (level.instrument.collAngleAdjustable)
				level.instrument.collAngleAdjustable = &tgt->angles.getObject(level.instrument.collAngleAdjustable->getName());

			// DLEV
			for (auto &meas : level.measDLEV)
			{
				// If DHOR specified, replace it and reset pointer:
				if (meas.dhor)
				{
					meas.dhor.reset(new TDLEV::TDHOR(*meas.dhor));

					if (meas.dhor->targetPos)
						meas.dhor->targetPos = &tgt->points.getObject(meas.dhor->targetPos->getName());
				}

				// Reset the pointer
				if (meas.targetPos)
					meas.targetPos = &tgt->points.getObject(meas.targetPos->getName());
			}
		}

		// ORIE
		for (auto &orierom : entry->measurements.fORIE)
		{
			// Reset the pointers to point to objects in the target core:
			orierom.instrumentPos = &tgt->points.getObject(orierom.instrumentPos->getName());

			for (auto &plrTgt : orierom.instrument.targets)
				if (plrTgt.second->distCorrectionAdjustable)
					plrTgt.second->distCorrectionAdjustable = &tgt->lengths.getObject(plrTgt.second->distCorrectionAdjustable->getName());

			// Measurements
			for (auto &meas : orierom.measORIE)
			{
				if (meas.targetPos)
					meas.targetPos = &tgt->points.getObject(meas.targetPos->getName());

				if (meas.target.distCorrectionAdjustable)
					meas.target.distCorrectionAdjustable = &tgt->lengths.getObject(meas.target.distCorrectionAdjustable->getName());
			}
		}

		// ECHO
		for (auto &echorom : entry->measurements.fECHO)
		{
			// Reset the pointers to point to objects in the target core:
			if (echorom.fMeasuredPlane)
				echorom.fMeasuredPlane = &tgt->planes.getObject(echorom.fMeasuredPlane->getName());

			// Measurements
			for (auto &meas : echorom.measECHO)
				if (meas.targetPos)
					meas.targetPos = &tgt->points.getObject(meas.targetPos->getName());
		}

		// ECVE
		for (auto &ecverom : entry->measurements.fECVE)
		{
			// Reset the pointers to point to objects in the target core:
			if (ecverom.fPtLine)
				ecverom.fPtLine = &tgt->points.getObject(ecverom.fPtLine->getName());

			if (ecverom.fMeasuredLine)
				ecverom.fMeasuredLine = &tgt->lines.getObject(ecverom.fMeasuredLine->getName());

			// Measurements
			for (auto &meas : ecverom.measECVE)
				if (meas.targetPos)
					meas.targetPos = &tgt->points.getObject(meas.targetPos->getName());
		}

		// ECSP
		for (auto &ecsprom : entry->measurements.fECSP)
		{
			// Reset the pointers to point to objects in the target core:
			if (ecsprom.p1)
				ecsprom.p1 = &tgt->points.getObject(ecsprom.p1->getName());

			if (ecsprom.p2)
				ecsprom.p2 = &tgt->points.getObject(ecsprom.p2->getName());

			// Measurements
			for (auto &meas : ecsprom.measECSP)
				if (meas.targetPos)
					meas.targetPos = &tgt->points.getObject(meas.targetPos->getName());
		}

		// DVER
		for (auto &dver : entry->measurements.fDVER)
		{
			// Reset the pointers to point to objects in the target core:

			if (dver.station)
				dver.station = &tgt->points.getObject(dver.station->getName());

			if (dver.targetPos)
				dver.targetPos = &tgt->points.getObject(dver.targetPos->getName());
		}

		// RADI
		for (auto &radi : entry->measurements.fRADI)
		{
			// Reset the pointers to point to objects in the target core:

			if (radi.station)
				radi.station = &tgt->points.getObject(radi.station->getName());

			if (radi.targetPos)
				radi.targetPos = &tgt->points.getObject(radi.targetPos->getName());
		}

		// OBSXYZ
		for (auto &obsxyz : entry->measurements.fOBSXYZ)
		{
			// Reset the pointers to point to objects in the target core:

			if (obsxyz.station)
				obsxyz.station = &tgt->points.getObject(obsxyz.station->getName());

			if (obsxyz.targetPos)
				obsxyz.targetPos = &tgt->points.getObject(obsxyz.targetPos->getName());

			// Update the tree position
			obsxyz.positionInTree = tree_iter;
		}

		// INCLY
		for (auto &inclyrom : entry->measurements.fINCLY)
		{
			// Measurements
			for (auto &meas : inclyrom.measINCLY)
				if (meas.targetPos)
					meas.targetPos = &tgt->points.getObject(meas.targetPos->getName());
		}

		// PDOR
		auto &pdor = entry->measurements.fPDOR;

		// Reset the pointers to point to objects in the target core:
		if (pdor.calaPt)
			pdor.calaPt = &tgt->points.getObject(pdor.calaPt->getName());

		if (pdor.orientationPt)
			pdor.orientationPt = &tgt->points.getObject(pdor.orientationPt->getName());

		if (pdor.targetPos)
			pdor.targetPos = &tgt->points.getObject(pdor.targetPos->getName());

		// ECWS
		for (auto &ecwsrom : entry->measurements.fECWS)
		{
			// Measurements
			for (auto &meas : ecwsrom.measECWS)
			{
				if (meas.targetPos)
					meas.targetPos = &tgt->points.getObject(meas.targetPos->getName());
			}
		}

		// ECWI
		for (auto &ecwirom : entry->measurements.fECWI)
		{
			// Measurements
			for (auto &meas : ecwirom.measECWI)
			{
				if (meas.targetPos)
					meas.targetPos = &tgt->points.getObject(meas.targetPos->getName());
			}
		}
	}
}

void TLGCData::copyInstruments(TLGCData const *const src, TLGCData *tgtData)
{
	// Copy the instruments and targets:
	tgtData->instruments = src->instruments;

	// Reset the pointers to instruments and targets and to adjustable objects in each concerned instrument/target:

	// Polar targets:
	for (auto &polar : tgtData->instruments.fPOLAR)
	{
		// Replace the instrument in the memory
		polar.second.reset(new TInstrumentData::TPOLAR(*polar.second));

		for (auto &tgt : polar.second->targets)
		{
			// Replace the target in the memory
			tgt.second.reset(new TInstrumentData::TPOLAR::TTarget(*tgt.second));

			if (tgt.second->distCorrectionAdjustable)
				tgt.second->distCorrectionAdjustable = &tgtData->lengths.getObject(tgt.second->distCorrectionAdjustable->getName());
		}
	}

	for (auto &camd : tgtData->instruments.fCAMD)
	{
		// Replace the instrument in the memory
		camd.second.reset(new TInstrumentData::TCAMD(*camd.second));

		for (auto &tgt : camd.second->targets)
			// Replace the target in the memory
			tgt.second.reset(new TInstrumentData::TCAMD::TTarget(*tgt.second));
	}

	for (auto &incl : tgtData->instruments.fINCL)
	{
		// Replace the instrument in the memory
		incl.second.reset(new TInstrumentData::TINCL(*incl.second));
	}

	// EDM targets:
	for (auto &edm : tgtData->instruments.fEDM)
	{
		// Replace the instrument in the memory
		edm.second.reset(new TInstrumentData::TEDM(*edm.second));

		for (auto &tgt : edm.second->targets)
		{
			// Replace the target in the memory
			tgt.second.reset(new TInstrumentData::TEDM::TTarget(*tgt.second));

			if (tgt.second->distCorrectionAdjustable)
				tgt.second->distCorrectionAdjustable = &tgtData->lengths.getObject(tgt.second->distCorrectionAdjustable->getName());
		}
	}

	// Levelling instrument:
	for (auto &level : tgtData->instruments.fLEVEL)
	{
		// Replace the instrument in the memory
		level.second.reset(new TInstrumentData::TLEVEL(*level.second));

		if (level.second->collAngleAdjustable)
			level.second->collAngleAdjustable = &tgtData->angles.getObject(level.second->collAngleAdjustable->getName());

		for (auto &tgt : level.second->targets)
			// Replace the target in the memory
			tgt.second.reset(new TInstrumentData::TLEVEL::TTarget(*tgt.second));
	}

	for (auto &scale : tgtData->instruments.fSCALE)
		// Replace the instrument in the memory
		scale.second.reset(new TInstrumentData::TSCALE(*scale.second));

	// HLSR instrument
	for (auto &hlsr : tgtData->instruments.fHLSR)
		// Replace the instrument in the memory
		hlsr.second.reset(new TInstrumentData::THLSR(*hlsr.second));

	// WPSR instrument
	for (auto &wpsr : tgtData->instruments.fWPSR)
		// Replace the instrument in the memory
		wpsr.second.reset(new TInstrumentData::TWPSR(*wpsr.second));
}

void TLGCData::updateAdjustableObjectsPointers(TLGCData *d)
{
	// Update the iterators in points:
	for (auto &p : d->points)
	{
		// If frameTreePosition is unknown, continue
		if (p.getFrameTreePosition() == TDataTreeIterator())
			continue;

		// Get the id of the node:
		auto nodeId = (*p.getFrameTreePosition())->ID;

		// Loop the tree and find the node with the same id,
		// update the frameTreePosition to the found node:
		for (auto it = d->tree.begin(); it != d->tree.end(); ++it)
			if ((*it)->ID == nodeId)
			{
				p.setFrameTreePosition(it);
				break;
			}
	}

	// Update the pointers in lines:
	for (auto &l : d->lines)
		if (l.getLinePoint())
			l.setLinePoint(&d->points.getObject(l.getLinePoint()->getName()));

	// Update the pointers in planes:
	for (auto &p : d->planes)
		if (p.getReferencePoint())
			p.setReferencePoint(&d->points.getObject(p.getReferencePoint()->getName()));
}

#if USE_SERIALIZER

void TLGCData::serialize(ObjectSerializer &obj) const
{
	obj.addProperty("angles", angles);
	obj.addProperty("comments", comments);
	obj.addProperty("config", config);
	obj.addProperty("fLSRelatedInfo", fLSRelatedInfo);
	obj.addProperty("fMeasInfo", fMeasInfo);
	obj.addProperty("fPointInfo", fPointInfo);
	obj.addProperty("fRelErrors", fRelErrors);
	obj.addProperty("fUEOIndices", fUEOIndices);
	obj.addProperty("instruments", instruments);
	obj.addProperty("islgc1", islgc1);
	obj.addProperty("lengths", lengths);
	obj.addProperty("lines", lines);
	obj.addProperty("planes", planes);
	obj.addProperty("points", points);
	obj.addProperty("sags", sags);
	obj.addProperty("stat", stat);
	obj.addProperty("tree", tree);
	obj.addProperty("slaveGroups", slaveGroups);
	obj.addProperty("pointConstraintGroups", pointGroups);
	obj.addProperty("sagPointPairs", sagPointPairs);
}

void TMeasurementsGlobal::serialize(ObjectSerializer &obj) const
{
	obj.addProperty("fNumANGL", fNumANGL);
	obj.addProperty("fNumZEND", fNumZEND);
	obj.addProperty("fNumDIST", fNumDIST);
	obj.addProperty("fNumPLR3D", fNumPLR3D);
	obj.addProperty("fNumDLEV", fNumDLEV);
	obj.addProperty("fNumDLEVDHOR", fNumDLEVDHOR);
	obj.addProperty("fNumDHOR", fNumDHOR);
	obj.addProperty("fNumECTH", fNumECTH);
	obj.addProperty("fNumECDIR", fNumECDIR);
	obj.addProperty("fNumDSPT", fNumDSPT);
	obj.addProperty("fNumDVER", fNumDVER);
	obj.addProperty("fNumUVEC", fNumUVEC);
	obj.addProperty("fNumUVD", fNumUVD);
	obj.addProperty("fNumECHO", fNumECHO);
	obj.addProperty("fNumECSP", fNumECSP);
	obj.addProperty("fNumECVE", fNumECVE);
	obj.addProperty("fNumORIE", fNumORIE);
	obj.addProperty("fNumPDOR", fNumPDOR);
	obj.addProperty("fNumRADI", fNumRADI);
	obj.addProperty("fNumOBSXYZ", fNumOBSXYZ);
	obj.addProperty("fNumINCLY", fNumINCLY);
	obj.addProperty("fNumROLLY", fNumROLLY);
	obj.addProperty("fNumECWS", fNumECWS);
	obj.addProperty("fNumECWI", fNumECWI);
}

void TPointGlobal::serialize(ObjectSerializer &obj) const
{
	obj.addProperty("fNumCala", fNumCala);
	obj.addProperty("fNumVx", fNumVx);
	obj.addProperty("fNumVy", fNumVy);
	obj.addProperty("fNumVz", fNumVz);
	obj.addProperty("fNumVxy", fNumVxy);
	obj.addProperty("fNumVxz", fNumVxz);
	obj.addProperty("fNumVyz", fNumVyz);
	obj.addProperty("fNumVxyz", fNumVxyz);
}

void TLGCData::TLSRelatedInfo::serialize(ObjectSerializer &obj) const
{
	obj.addProperty("fNumberOfLSIterations", fNumberOfLSIterations);
	obj.addProperty("fS0APosteriori", fS0APosteriori);
	obj.addProperty("fChiLoLimit", fChiLoLimit);
	obj.addProperty("fChiUpLimit", fChiUpLimit);
};

#endif // USE_SERIALIZER
