// SPDX-License-Identifier: MIT
// The bench IOP's save state: every part's fields, both ways (bozo/state.h). Its processor, its memory, its devices
// (the DMA controller and its SIF FIFO, the CDVD drive, the SPU2 with its sound memory, the SIO2 with the pad and the
// memory card's contents), the SIF side. What is rebuilt from the run's own files is not saved: the BIOS and ROM1/ROM2,
// the disc. The logs and the profile's counters are not state.
#include "iop.h"

#include "bozo/state.h"

#include <cstdio>

namespace bozo::bench_iop
{
    void Cpu::serialize(state::Archive &a)
    {
        state::fields(a, gpr, hi, lo, pc, cop0, cycle, interruptsTaken, nextPc_, currentPc_, inDelaySlot_, branchTaken_,
                      loadReg_, loadValue_, pendingReg_, pendingValue_);
        state::require(a, loadReg_ < 32 && pendingReg_ < 32, "the IOP's load in flight names no register");
    }

    void MemoryBus::serialize(state::Archive &a)
    {
        state::fields(a, ram, scratch);
        state::require(a, ram.size() == kRamBytes && scratch.size() == kScratchBytes, "the IOP's memory has another size");
        fastRam = ram.data();
    }

    void Dma::serialize(state::Archive &a)
    {
        for (Channel &c : ch_)
            state::fields(a, c.madr, c.bcr, c.chcr, c.tadr);
        state::fields(a, dpcr_, dicr_, dpcr2_, dicr2_, sif1Fifo_, sif1Left_, sif1InTransfer_, sif1Last_);
        // saved at a safe point: no transfer is running
        sif0Running_ = sif1Running_ = false;
    }

    void Cdvd::serialize(state::Archive &a)
    {
        state::fields(a, engaged_, now_, due_, nCommand_, ready_, error_, intrStat_, status_, sticky_, sCommand_, sReady_,
                      decSet_, howTo_, nParams_, sParams_, sResult_, nParamCount_, sParamCount_, sResultCount_,
                      sResultPos_, key_, keyXor_, action_, spinning_, reading_, seekDone_, waitingDma_, abort_, current_,
                      seekTo_, sectorCount_, buffered_, speed_, spindle_, blockSize_, readTime_, rotation_, sector_,
                      sectorRead_, configMode_, configArea_, configBlocks_, configIndex_, clockFields_, nvm,
                      mechaVersion);
        state::require(a, nParamCount_ <= nParams_.size() && sParamCount_ <= sParams_.size() &&
                              sResultCount_ <= sResult_.size() && sResultPos_ <= sResult_.size() && nvm.size() == 1024 &&
                              sector_.size() <= 2064,
                       "the IOP's drive state is out of range");
    }

    void Spu2::serialize(state::Archive &a)
    {
        for (Core &c : cores_)
        {
            state::pod(a, c);
            for (Voice &v : c.voices)
                state::flags(a, v.modulated, v.noise, v.blockDecoded);
            state::flags(a, c.irqEnable, c.fxEnable, c.adma, c.dmaRead, c.dmaPtrSet);
            if (a.loading())
            {
                c.revbPos &= 63u;
                for (Voice &v : c.voices)
                    v.env.phase = static_cast<uint8_t>(v.env.phase > 4 ? 0 : v.env.phase);
            }
        }
        state::fields(a, sound_, regs_, spdifOut_, spdifInfo_, spdifMode_, spdifMedia_, spdifProtect_, playMode_, irqDma_,
                      lastClock_, cycles_, outPos_);
        state::require(a, sound_.size() == 0x100000, "the IOP's sound memory has another size");
        outPos_ &= 0x1FFu;
    }

    void Sio2::serialize(state::Archive &a)
    {
        state::fields(a, cmdQueue_, portCtrl0_, portCtrl1_, ctrl_, cmdStat_, portStat_, fifoStat_, fifoTx_, fifoRx_, iStat_,
                      tx32_, rx32_, port_, queueRead_, queueComplete_, queuePos_, commandLength_, dmaBlockSize_, in_,
                      out_, dmaDue_);
        state::pod(a, pad_);
        state::flags(a, pad_.config, pad_.analogLight, pad_.analogLocked, pad_.stage);
        for (Card *c : {&card_, &card2_})
        {
            state::fields(a, c->sector, c->transfer, c->term, c->goodSector);
            // the card's contents (the game may have written it before the state): the whole image, written back
            bool present = c->file != nullptr;
            state::fields(a, present);
            std::vector<uint8_t> image;
            if (!a.loading() && c->file)
            {
                image.resize(c->size);
                std::fseek(c->file, 0, SEEK_SET);
                image.resize(std::fread(image.data(), 1, image.size(), c->file));
            }
            state::fields(a, image);
            if (a.loading() && present)
            {
                state::require(a, c->file != nullptr && image.size() == c->size,
                               "the state has a memory card this run has not (PS2X_BENCH_IOP_CARD) or of another size");
                std::fseek(c->file, 0, SEEK_SET);
                std::fwrite(image.data(), 1, image.size(), c->file);
                std::fflush(c->file);
            }
        }
    }

    void Devices::serialize(state::Archive &a)
    {
        for (Counter &c : counters_)
            state::fields(a, c.count, c.mode, c.target, c.last, c.rest);
        state::fields(a, istat_, imask_, ictrl_, plain_, now_, nextDue, msflg, mscom, smflg, smcom, sifCtrl);
        dma.serialize(a);
        cdvd.serialize(a);
        spu2.serialize(a);
        sio2.serialize(a);
    }

    void Iop::serialize(state::Archive &a)
    {
        a.begin("bench-iop-cpu");
        cpu_.serialize(a);
        a.end();
        a.begin("bench-iop-memory");
        bus_->serialize(a);
        a.end();
        a.begin("bench-iop-devices");
        devices_.serialize(a);
        a.end();
        state::fields(a, eeSif0Armed_, dmaId_, softRegs_, fieldsPerSecond);
        if (a.loading())
            devices_.nextDue = 0;
    }
}
