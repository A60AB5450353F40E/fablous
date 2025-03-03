# CHIP-2025-03 Faster Blocks for Bitcoin Cash

        Title: CHIP-2025-03 Faster Blocks for Bitcoin Cash
        First Submission Date: 2025-03-01
        Owners: bitcoincashautist (ac-A60AB5450353F40E)
        Type: Technical
        Layers: Consensus, Mining, SPV
        Status: Draft
        Last Edit Date: 2025-03-01

## Contents

## Summary

This CHIP proposes cutting block times from 10 minutes to 2 minutes to boost transaction reliability, accelerate confirmations, refine DeFi precision, and smooth miner rewards—all while preserving BCH’s scalability, security, and decentralization.
By revisiting a foundational aspect of the protocol, we aim to address UX bottlenecks without compromising the network’s core strengths: scalability, security, and decentralization.
The following sections outline the motivation, benefits, and technical considerations for this shift, inviting community input to refine and validate the approach.

## Deployment

The CHIP is early stages so no activation timeline is proposed yet.

## Motivation

The Bitcoin Cash network targets a 10-minute average block time, yet individual intervals vary due to the random nature of proof-of-work (PoW) mining.
Even with steady hash power, **only every fourth transaction a user makes confirms within 10 minutes**, while every second transaction exceeds 17 minutes ([Erlang distribution](https://en.wikipedia.org/wiki/Erlang_distribution)).
This discrepancy from the 10-minute target arises because, despite shorter block intervals being more numerous, longer block intervals dominate the timeline.

**Figure 1: Example Random Durations with 10-Minute Average**
<p align="center"><img src="img/fig1.png"></img></p>

In this example, the average is 10 minutes (70 minutes total divided by 7 block intervals), with five short intervals, yet 46 of the 70 minutes are consumed by longer ones.
Users initiating transactions are more likely to hit these delays, fostering adages like "A watched block never confirms."
This gap between expectation (10 minutes) and reality (over 17 minutes more often than not) frustrates users, especially when counterparties require confirmations.

This isn’t just a crypto quirk: real-world wait times show similar pain points.
Call center studies offer insight into tolerance thresholds: a 2014 American Express survey pegs 13 minutes as the maximum acceptable wait, while a 2017 Arise study notes two-thirds of customers expect two minutes or less ([source](https://www.icmi.com/resources/2017/what-do-customers-really-think-about-long-wait-times)).
With BCH's 60% chance of the first confirmation exceeding 13 minutes, UX suffers, risking user retention and adoption.

Unless we can convince ALL the counterparties to accept 0-conf, our user's experience will often suffer whenever they do business with counterparties who require block confirmation(s).
This variance doesn't just affect single confirmations—it extends to multi-confirmation scenarios too:

- Total wait time will vary (e.g., a 6-conf won't always take 60 minutes, 1 out of 5 times it will take more than 90 minutes).
- It will often take long for progress to update (due to 1-conf variance), leaving users to wonder whether something went wrong, especially with counterparties which don't even show progress until there's at least 1 confirmation.

### The 0-Conf Adoption Challenge

Zero-confirmation (0-conf) cash transactions shine within their ecosystem, offering fast payments for goods and services.
However, interactions with multi-coin services (e.g., BitPay, Coinbase) introduce delays when confirmations are required.
Adoption strategies have included:

- **Convincing Major Players**: These services often prioritize larger coins, making it tough for BCH's 0-conf advantages to break through the noise.
- **Growing The 0-Conf Ecosystem**: Progress is steady but limited by developer bandwidth and competition from other chains.

New users often onboard via established services, where confirmation delays can sour their first BCH experience.
Reducing block times to 2 minutes offers a practical workaround: it slashes 1-conf waits into the realm of user tolerance (e.g., 99% under 13 minutes), making BCH instantly more competitive without requiring widespread 0-conf buy-in upfront.
As faster confirmations draw in users and merchants, the expanded ecosystem could naturally tip the scales toward 0-conf acceptance—more players mean more opportunities for instant payments.
This CHIP doesn’t abandon 0-conf advocacy; instead, it strengthens it by easing the on-ramping friction that holds adoption back.

Similarly, zero-confirmation (0-conf) DeFi transactions excel within their ecosystem, enabling seamless on-chain trades and smart contract interactions.
Yet, transitioning from DeFi to cash payments introduces friction, as DeFi 0-conf transactions can’t leverage double-spend proofs (DSPs) or zero-confirmation escrows (ZCEs).
Users looking to spend DeFi proceeds face a 1-conf delay—currently 17+ minutes half the time—or merchants accepting 0-conf take on added risk.
A 2-minute target block time cuts this wait to 3.4 minutes in typical case, narrowing the gap between DeFi’s speed and cash’s practicality, allowing smoother transition between the two worlds.

### DeFi UTXO Contention

DeFi functions well with 0-conf, where user actions create long unconfirmed chains of transactions.
Due to the asynchronous nature of user actions and the public mempool, two users may attempt to act on the same UTXO simultaneously.
Until a block is mined, neither knows for certain which transaction will be rejected. From one user’s perspective, their entire chain of actions could be rolled back once a block confirms—often preventing immediate replay in the next block if another user has spent a dependency UTXO.
This risk grows as DeFi adoption on BCH increases, threatening reliability for an expanding user base.
Beyond the cash-to-DeFi friction noted earlier, block times also affect DeFi’s internal consistency.
Reducing block times from 10 minutes to 2 minutes wouldn't eliminate mempool contention, but it would cut the average recovery wait from 10+ minutes to 2+ minutes, enabling faster retries and improving user experience for all participants.

### Miner Extractable Value (MEV)

Smart contract UTXOs, depending on their design, may allow miners to reorder 0-conf transactions for profit—a phenomenon known as Miner Extractable Value (MEV).
For example, miners could rearrange blind buy or sell offers to maximize their own gains (e.g., by pairing orders to widen the spread).
If a chain of such transactions is reordered, it could break dependent transactions, similar to the UTXO contention issue above.
Reducing block times from 10 minutes to 2 minutes wouldn’t eliminate this problem, but it would shorten the average recovery wait from 10+ minutes to 2+ minutes, allowing users to retry faster.

Additionally, shorter block intervals could reduce the incentive for MEV extraction.
With less time between blocks, fewer transactions accumulate in the mempool, limiting opportunities for miners to manipulate orderings profitably.
Consider a 40-minute outlier interval under the current system: the mempool could fill with MEV-rich transactions, and when a block finally confirms, many frustrated users might discover—after a long wait—that their transactions failed.
With 2-minute blocks, users would learn of failures sooner, and the lower accumulation of transactions per interval would decrease the likelihood of such disruptions.
This enhances DeFi reliability and user trust, supporting broader adoption.

## Benefits

### Instant Improvement in 1-Confirmation Experience

Services like payment processors and multi-coin wallets often require one confirmation, yet with 10-minute blocks, 75% of BCH waits exceed 10 minutes, and 60% surpass 13 minutes—beyond most users’ tolerance.
A 2-minute target flips this: only 1% of waits exceed 13 minutes, and 99% fall within acceptable limits.
The typical 1-conf wait drops from 17 minutes to just 3.4 minutes—a 80% reduction—delivering an immediate UX upgrade without needing external cooperation.
Compare this to Litecoin’s 2.5-minute blocks (typical 1-conf wait 4.3 minutes): BCH would leap ahead, offering a snappier experience than a key competitor.
As users and merchants get used to faster confrimations, it could reinforce 0-conf adoption as a byproduct.

**Table 3: Updated Likelihood of 1-Conf Wait Time Exceeding N Minutes**
<p align="center"><img src="img/fig4.png"></img></p>

Take a practical example: A user swaps tokens on a BCH DeFi app for $1000 in BCH, then wants to buy a laptop from an online store requiring 1-conf.
Today, they wait 17+ minutes half the time for that confirmation—long enough to get annoyed and complain on social media.
With 2-minute blocks, the typical wait drops to 3.4 minutes, fast enough to keep the transaction seamless.
This fluidity between DeFi and cash not only retains users but also attracts merchants, who see BCH as both quick and reliable.

Main beneficiaries:

- Cash Users: Individuals paying for goods and services outside the BCH 0-conf ecosystem (e.g., via BitPay or Coinbase Commerce) enjoy faster transaction clearance.
- DeFi Users: Those transitioning from 0-conf DeFi trades to cash payments face reduced delays, smoothing cross-ecosystem interactions.
- New Users: First-time BCH buyers using services requiring 1-conf (e.g., multi-coin wallets or exchanges) experience a quicker, more positive onboarding.
- Reluctant Merchants: Small businesses or online stores hesitant about 0-conf can adopt BCH with faster 1-conf payments, boosting acceptance.
- Advocates: Educators and promoters gain a compelling narrative ("faster than Litecoin"), simplifying outreach to newcomers.

### Enhanced Multi-Confirmation Experience

Exchanges targeting a 1-hour wait (e.g., 6 confs at 10 min, 30 at 2 min) benefit from reduced variance and frequent updates with 2-minute blocks, improving perceived progress.

**Table 4: Updated Likelihood of 1-Hour Target Wait Time Exceeding N Minutes**
<p align="center"><img src="img/fig5.png"></img></p>

Main beneficiaries:

- Exchange Users: Individuals moving funds to or between exchanges see more predictable wait times for multi-confirmation transfers.
- Cross-Chain Traders: Users performing atomic swaps across blockchains benefit from faster, more reliable confirmation windows.
- Arbitrage Traders: Those capitalizing on price differences gain efficiency, enhancing liquidity for the broader BCH ecosystem.
- High-Value Buyers: Customers purchasing big-ticket items (e.g., electronics, real estate) with BCH enjoy quicker transaction finality.
- Payment Gateways: Services batching customer transactions into single withdrawals can process them more consistently within set timeframes.

### Potential 0-Conf Adoption Benefits

By reducing block times to 2 minutes, BCH becomes more appealing to new users and services that currently shy away from 0-conf due to first confirmation delays.
A larger, more active user base creates a virtuous cycle: more merchants adopt BCH, increasing the opportunities for instant 0-conf transactions.
Additionally, faster confirmations lower the perceived risk of accepting 0-conf payments, as merchants can fall back to 1-conf with minimal delay if needed.
This bridges the gap between 0-conf’s speed and the security of confirmations, making BCH an everyday cash and DeFi powerhouse.

Main beneficiaries:

- Hesitant Merchants: Businesses wary of 0-conf risks can rely on fast 1-conf as a fallback, gradually building trust in instant payments.
- DeFi Users: Participants in 0-conf DeFi transactions face fewer disruptions from UTXO contention and miner value extraction (MEV), thanks to faster block resolutions.
- App Developers: Creators of wallets and payment apps can more convincingly promote BCH as both fast and secure, appealing to a wider audience.
- Casual Users: Everyday spenders (e.g., buying coffee) benefit from an expanding 0-conf ecosystem as merchant adoption grows.

### Blockchain Time Granularity

BCH's clock only ticks when a block is mined, meaning our clock precision is tied to target block time.
Shortening the target block time would improve granularity for smart contract applications that use locktime, meaning time could be handled with better precision, e.g., a smart contract locking funds for 1 hour shifts from ~6 blocks (20% chance of exceeding 90 minutes) to ~30 blocks (20% chance of exceeding 70 minutes), making timeouts more predictable.
Similarly, block reward payouts would happen more often, where small pools might see payout gaps shrink from hours to minutes, leveling the field with big players.

Main beneficiaries:

- Smart contract developers: able to specify lock times with more precision (blocks height increments more often, median-time-past jumps for less seconds with each block)
- DeFi Users: contracts that use locktimes would be more lively
- Miners: Smaller mining pools experience less reward variance over time, improving operational predictability.

## Technical Description

Changing the block time target from 10 minutes to 2 minutes touches core protocol mechanics, presenting challenges we must solve to deliver faster confirmations without breaking BCH’s backbone.
Key areas include:

- Consensus Rules:
    - Block Subsidy: Halving schedule tied to block height needs recalibration for 5x faster blocks.
    - Difficulty Adjustment Algorithm (DAA): Must retarget for 2-minute intervals.
    - Adaptive Blocksize Limit Algorithm (ABLA): May need tuning to align with faster block cadence.
- Timekeeping:
    - Median-Time-Past (MTP): Shorter intervals tighten timestamp precision, impacting locktime reliability.
    - TX Locktime & Script VM Opcodes: Must adjust for backwards-compatibility and finer granularity, unlocking DeFi benefits.
- Mining Mechanics:
    - Coinbase Block Height Commitments: Height-based references need redefinition.
    - Per-Block Sigcheck Limits: Confirm current implementation would scale them proportionately.
- Network & Clients:
    - Orphan Rates & Pool Centralization: Shorter blocks might increase orphans, risking miner consolidation—mitigation is critical.
    - Block Header Overheads: SPV wallets face 5x more headers (~12 MB/year), testing low-bandwidth resilience.
    - Explorers/Indexers/SPV Clients: Tools assuming 10-minute blocks need updates.
- Future Flexibility:
    - Future-Proofing: Could we tweak again or adopt uncle block merging (e.g., for orphan recovery) later?

For this CHIP to succeed, we’ll need rigorous solutions to minimize breakage of client software, preserve security and decentralization while slashing those 17+ minute waits.

### Blockchain Time Abstraction

To future-proof block time tweaks, we introduce "blockchain time" -- an idealized seconds-since-genesis metric based on height and target block time.
Today, with 10-minute blocks (600 seconds), it is simple:

`blockchain_time = block_height * 600`

At activation (height `H_a`), we switch to 2-minute blocks (120 seconds):

`blockchain_time = H_a * 600 + (block_height - H_a) * 120`

This abstraction replaces raw height in consensus rules -- DAA, nLocktime, script opcodes, etc. -- so future block time changes (e.g., 1 minute) won't break dependencies.
It's a one-time compatibility shift for a lifetime of flexibility.

### Block Subsidy

To keep the emission schedule on track with 2-minute blocks, we scale the subsidy inversely (1/5th per block):

```
CAmount GetBlockSubsidy(int64_t nBlockchainTime, const Consensus::Params& consensusParams)
{
    int halvings = nBlockchainTime / consensusParams.nSubsidyHalvingInterval;
    if (halvings >= 64)
        return 0;

    CAmount nSubsidy = 50 * COIN * consensusParams.nTargetBlockTime / 600; // Scale by target time (120/600 = 1/5)
    nSubsidy >>= halvings; // Halve every ~4 years (126M seconds)
    return nSubsidy;
}
```

Integer division cuts the subsidy to zero after 29 halvings (not 32), lopping off 0.0147 BCH at the tail.
Earlier epochs lose 0.0987 BCH total due to rounding.
Net result: 20,999,999.8635 BCH emitted vs. 20,999,999.9769 BCH -- a 0.1134 BCH shortfall (11.34M sats).
Negligible in the grand scheme, but worth noting for transparency.

### Difficulty Adjustment Algorithm (DAA)

BCH’s ASERT DAA targets 10-minute blocks via:

- `target_timestamp = (height + 1 - activation_height) * IDEAL_BLOCK_TIME`
- `next_target = target_at_activation * 2^((last_timestamp - target_timestamp) / tau)`

For 2-minute blocks, we swap height with blockchain time and the `+ 1` with `target_block_time`:

- `target_timestamp = blockchain_time + target_block_time - H_a * 600`
- `next_target = target_at_activation * 2^((last_timestamp - target_timestamp) / tau)`

The half-life (tau) is specified in seconds and remains the same, meaning ASERT's response intensity will remain the same -- for every 2 days ahead of schedule a block's timestamp gets, difficulty doubles.

### Adaptive Blocksize Limit Algorithm (ABLA)

ABLA dynamically adjusts the block size limit based on mined block sizes, using a control function (ε) and an elastic buffer (β).
Its current tuning assumes 10-minute blocks through parameters like the forget factor (γ) and decay rate (θ), which control adjustment speed over time.
With 2-minute blocks (5x faster), we scale these time-sensitive parameters to preserve responsiveness over real-world time, not just block height.
Additionally, we scale the overall limit to maintain network bandwidth proportional to the original design.

Using the "blockchain time" abstraction, the block size limit becomes:

- y_n = (ε_n + β_n) * target_block_time / 600

For 2-minute blocks (target_block_time = 120 seconds), this reduces the initial 32 MB limit (ε0 + β0 = 32,000,000) to 6.4 MB, keeping bandwidth in check as blocks arrive 5x more often.

Time-sensitive parameters are scaled similarly:

- γ' = γ · (target_block_time / 600) = 1/37938 · 120/600 = 1/189690
- θ' = θ · (target_block_time / 600) = 1/37938 · 120/600 = 1/189690

Other constants (ζ = 1.5, δ = 10, ε0 = 16,000,000, β0 = 16,000,000) remain unchanged, as they govern asymmetry, gearing, and initial values, not time directly.

This ensures ABLA adapts smoothly to 2-minute blocks, maintaining its intended adjustment pace while capping bandwidth growth.

### Median Time Past (MTP)

MTP definition remains that of the past 11 blocks.

### Legacy Transaction Locktime and Input Sequence

To ensure backwards compatibility, transaction `nLocktime` values are evaluated against `blockchain_time / 600`, normalizing them to the original 10-minute block scale.
This preserves the behavior of existing time-locked transactions as if the block time remained unchanged.
Similarly, the `nSequence` field for transaction inputs is interpreted under the same 10-minute assumption.

Affected script opcodes:

- OP_CHECKLOCKTIMEVERIFY and OP_CHECKSEQUENCEVERIFY (when used in height mode) evaluate `nLocktime` and `nSequence` against `blockchain_time / 600`, ensuring legacy contracts function as intended.
- OP_TXLOCKTIME and OP_INPUTSEQUENCENUMBER return the raw `nLocktime` and `nSequence` values from the transaction, unaltered by the block time change.
Contracts relying on these raw values (e.g., height-based logic assuming 10-minute intervals) remain unaffected.

This approach maintains compatibility with existing smart contracts and time-sensitive transactions, leveraging the blockchain time abstraction for consistency.
It also means that legacy locktime, sequence, and related opcodes won't benefit from increased granularity.

To reap those benefits without breaking legacy contracts, we will need new TX and input fields, and a new set of related opcodes.

### New Transaction Locktime and Input Sequence

We propose two additional transaction locktime and input sequence fields, serialized as 8-byte unsigned integers, and where highest 2 bits are used to set mode of operation:

- 0: evaluate against blockchain time
- 1: evaluate against block MTP
- 2: evaluate against block timestamp

This leaves 62 bits for timestamps, which won't be exhausted until 100 billion years.

### Coinbase Maturity

Currently, coinbase matures after 100 blocks.
To maintain the same amount of chainwork, we redefine that to 60,000 blockchain seconds.

### Rolling Checkpoints

Currently, the rolling checkpoints mechanism finalizes blocks once they've received 10 confirmations.
To maintain the same target time, we redefine that to finalize blocks older than 6,000 blockchain seconds.

### Coinbase Transaction Block Height Commitment

We will simply replace block height with blockchain time, and append target block time:

`<blockchain_time> <target_block_time> [anything]`

### Signature Check Limits

Per-block signature check limit already scales with block size limit, so it will adjust together with modified ABLA.

## Specification

## Security Analysis

## Implementations

## Test Cases

## Activation Costs

## Ongoing Costs

## Risk Assessment

## Evaluation of Alternatives

## Discussions

## Statements

## Acknowledgements

## Changelog

## Copyright

[MIT No Attribution](https://opensource.org/license/mit-0/).
