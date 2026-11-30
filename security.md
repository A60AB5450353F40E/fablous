## Security Analysis

### Proof-of-Work (PoW) Security Fundamentals

Before discussing impact on particular attack scenarios, we will go over Bitcoin Cash PoW Security mechanisms and examine the impact of faster blocks on each.

#### Summary of Impact on PoW Security Mechanisms

This proposal preserves the fundamental security model of Bitcoin Cash while adjusting operational parameters.

The following table summarizes what changes and what remains invariant:

| Category | Preserved | Changed |
|----------|-----------|---------|
| Chainwork | Chainwork accumulation rate, cost to rewrite fixed time intervals | Chainwork per block (1/10th per block, same per hour) |
| Hashpower | Difficulty/coinbase ratio, hashpower scarcity dynamics, attacker running costs calculations | Block difficulty (1/10th per block, same per hour) |
| Probabilistic finality | Whitepaper per confirmation finality calculations | |
| Economic | BCH emission rate, fee revenue rate, mining revenue rate | Disbursement granularity (smaller, more frequent payments) |
| Coinbase maturity | Wall-clock time (~1,000 min) | Block count (100 blocks → 1,000 blocks) |
| Bandwidth | Transactions per second capacity, bandwidth load | Block size (1/10th per block, same throughput) |
| ABLA | Growth and decay rates per unit time | Per block adjustment magnitude (1/10th per block) |
| MTP | 11 block window (10 intervals), running cost of timestamp manipulation | Wall-clock span (~100 min → ~10 min), one-time manipulation cost reduced |
| FTL | Node-local upper bound on header timestamps; the 2 hour limit remains the outer cap | Limit (2 hours → 12 minutes), clock (network-adjusted time → the node's own clock) |
| DAA | Response rate per unit time, ASERT half life (in seconds) | Blocks between adjustments (more frequent recalculation) |
| Tie-breaking | "First seen" tie-breaking method for competing chains | |
| Parking | Wall-clock lock-in unchanged at ~40 min, specified as 2,400 ticks (4 ten-minute block-equivalents); 2x requirement at and beyond it | Block count (4 blocks → 40 blocks); penalty below the lock-in (count-keyed tiers → a flat 12.5% of the defending work) |
| Finalization | Wall-clock time (~120 min via the aging gate), chainwork threshold | Block count (10 blocks → 100 blocks) |
| Orphan races | Acceptable threshold (<2%), transaction inclusion across competing blocks | Natural rate (modest increase due to ping fraction of block interval) |

The only change is the *granularity of work*: the network adds transactions and purchases chainwork in smaller, more frequent chunks, enabling faster settlement for recipients willing to accept proportionally smaller increments per confirmation.

#### Accumulated Chainwork

The network mints currency via the block reward schedule, accumulates transactions with fees in nodes' mempools, and offers both as payment for hashes: computational work that secures the chain by increasing the *cost-to-undo* of all blocks buried by the new tip.
This cost is typically referred to as "chainwork" and expressed as the expected number of hashes.

If there are multiple versions of blocks that are **deemed valid by the node's consensus rules**, and that extend the chain from the same ancestor block, then the version with the highest cumulative proof-of-work (blockchain tip's chainwork) shall be considered as the correct version.
This is commonly known as the "longest chain" rule, and is the defining feature of [Nakamoto Consensus](https://bitcoin.stackexchange.com/a/118315/137501).

An individual block's chainwork contribution is proportional to its difficulty, which is calculated from [block target](https://bitcoin.stackexchange.com/questions/105213/how-is-cumulative-pow-calculated-to-decide-between-competing-chains/105224#105224) and set by the difficulty adjustment algorithm (DAA).
With 1-minute blocks at 1/10th difficulty, ten blocks take 10 minutes to mine and contribute the same chainwork as one 10-minute block previously did.

#### Hashpower Scarcity

Chainwork represents what has already been spent, but an attacker must also *acquire* sufficient hashpower to attempt a rewrite.
A miner cannot even begin a 51% attack unless he can command more hashpower than the honest network.
This hashpower must come from somewhere: either existing mining hardware redirected from other uses, or new hardware manufactured and deployed.

Since the introduction of Bitcoin in 2009, SHA256d production has evolved from CPU mining to ASIC mining.
During the CPU era, any CPU in the world was a potential source of hashpower, but not anymore.
With SHA256d ASIC development, all the best hardware is now busy extracting and selling hashes to the only category of buyers: SHA256d blockchains.
The whole mining industry depends on their main buyers continuing to have purchasing power, which means that survival and growth of all SHA256d blockchains is in the interest of all SHA256d ASIC owners, because there's nobody else buying their product.
This distinguishes SHA256d from CPU-only or GPU-only algorithms, where any datacenter (including those currently running AI workloads) could be redirected to mine.
For example, Monero (XMR) is the dominant buyer of RandomX hashes, yet [just 5% of one Google datacenter could replace 100% of Monero's hashrate](https://github.com/monero-project/research-lab/issues/148).
This has been understood [since at least 2018](https://news.ycombinator.com/item?id=17173223), but is still not common knowledge.

For a dominant ASIC chain like BTC, there is effectively nowhere to acquire 51% hashpower.
Profitable hardware is already busy with honest mining, leaving only unprofitable offline hardware (machines whose electricity costs exceed their mining revenue at current prices) as a potential source.
However, bringing it online increases the attacker's costs, and there is unlikely to exist enough of it to double the world's SHA256d mining capacity.
A dominant pool may already command close to 51%, but attacking would destroy the value of what is practically the only buyer of SHA256d hashes, devastating their own balance sheet and future revenue prospects.

For a minority chain like BCH, the hashpower barrier is lower: a large BTC pool could redirect profitable hardware to temporarily dominate BCH.
However, if an attacker can redirect hashpower from BTC, so can defenders.
Honest miners observing an attack in progress could temporarily reinforce BCH with additional hashpower, turning the attack into a costly and unpredictable hash war.
The 2018 BCH–BSV hash war is a notable precedent ([Gonzalez J. G., "Defense by Hash War", 2023](https://nakamoto.observer/Defense_by_Hash_War.pdf)):

>1) On November 15, 2018, the first Bitcoin hash war
>occurred, in Bitcoin Cash block 556767.
>
>The power dispute was declared by a belligerent force
>that days before the event had a majority of hashpower
>in BCH. But during this hash war the 14% of BTC
>hashpower moved to BCH, mining at loss, ignoring the
>market price in short-term.
>
>The result was the victory of the BCH miners.
>Leaving BSV as a minority split.

Reinforcement of this kind need not come from the miners' own pockets: any party exposed to the chain — a large holder protecting their BCH position, a business with BCH revenue — can subsidize mining at a loss, and the arrangement leaves no on-chain trace of who paid.
The attacker faces unknowable risk: he cannot predict how much defensive hashpower might materialize, nor who is underwriting it, making cost-benefit calculations unreliable.
This uncertainty serves as a deterrent beyond the direct economic costs.

Hashpower relationships are independent of target block time: whether the target is 1 minute or 10 minutes, a miner with 50% hashpower has a 50% chance of winning the next block.
The [calculations](https://nakamotoinstitute.org/library/bitcoin/#calculations) from the whitepaper are independent of target block time and apply equally to 1-minute blocks.

#### Security Purchasing Power

Chainwork represents accumulated security, and hashpower scarcity constrains the supply.
Security purchasing power determines the *rate* at which the network can acquire new chainwork from that constrained supply.

The network must continuously *pay* for new hashpower to maintain and grow its security.
This payment has two components: block reward (newly minted coins) and transaction fees.
Together they form the coinbase, which the network offers to miners in exchange for their hashes.

    coinbase = block_reward + fees

We can view this as a marketplace: blockchain networks use their coinbase to bid for a commodity (SHA256d hashes) which miners produce.
Every blockchain with a Difficulty Adjustment Algorithm (DAA) has a built-in market maker.
When miners flood the market with too many hashes, blocks come too fast, and the DAA responds by raising the difficulty, effectively lowering the BCH paid per hash.
When miners withdraw their hashpower, blocks slow down, and the DAA lowers difficulty, raising the BCH paid per hash to attract sellers back.
This is precisely how an Automated Market Maker (AMM) works in DeFi: an algorithm that automatically adjusts prices based on supply and demand, without any human intervention or external price feeds.
With this perspective, we can view each blockchain as a distinct decentralized exchange (DEX) where a particular algorithm's hashes are traded for the blockchain's native currency.

However, miners pay real-world costs (electricity, hardware, facilities) denominated in fiat.
The coinbase only purchases hashpower if miners can sell it for enough fiat to cover their costs.
This means the *effective* security purchasing power depends on market price:

    effective_purchasing_power = (block_reward + fees) * market_price

A blockchain with a large coinbase but low market price may attract less hashpower than a blockchain with a smaller coinbase but higher market price.
This is why market capitalization loosely correlates with hashpower: miners follow revenue, and revenue depends on both coinbase amount and price.

For a minority chain like BCH, the security purchasing power is smaller than BTC's in absolute terms.
However, what matters for security is not the absolute value but the *cost to attack relative to the attacker's resources and potential gains*.
A rational attacker weighs the cost of acquiring sufficient hashpower against the value he could extract through double-spends or other exploits.
If the potential gain is small (because transaction values are modest or recipients wait for sufficient confirmations), even a modest coinbase value provides adequate protection.

In the long term, security purchasing power will depend entirely on fee revenue, as the block reward diminishes according to the halving schedule.
This requires the network's economy to grow, bringing in increasing transaction volume and fee revenue.
Thanks to the adaptive blocksize limit algorithm (ABLA), the network can scale to accommodate that growth.

Under this proposal, the network's security purchasing power remains constant: the coinbase offered per hour is unchanged.
What changes is the disbursement schedule: miners receive smaller, more frequent payments, matching the smaller, more frequent work increments they provide.

The same principle applies to ABLA: its control parameters scale with block time.
When block time decreases by a factor of 10, the per-block adjustment rate decreases by the same factor.
Ten consecutive full 1-minute blocks adjust the limit by the same percentage as one full 10-minute block, preserving the same growth and decay rates over wall-clock time.

#### Gaps Left by Nakamoto Consensus

The key innovation of Bitcoin was solving the double-spend problem by introducing the proof-of-work method to differentiate between two equally valid histories.
It is not just hashing, and it is not just chained hashing, because it would not work without a difficulty adjustment algorithm to calibrate difficulty against the supply of hashes.
The DAA not only maintains blockchain cadence, but also maps chainwork cost of blocks to real-world value.
This is because miners are oracles, feeding external information into the consensus system:

- Directly feeding in [block timestamps](https://nakamotoinstitute.org/library/bitcoin/#timestamp-server)
- Indirectly revealing the price of hashes in the blockchain's native currency (satoshis per hash, derivable from block target and coinbase amount)

The price of hashes indirectly maps to the real-world value of the network, because producing hashes costs real-world resources, assuming the coinbase amount must be at least worth the production costs.
The DAA works as an AMM, and through their operations miners are arbitraging between real-world exchanges (where Bitcoin trades for fiat) and on-chain exchange of Bitcoin for their hashes.
The DAA is the beating heart of the system, and remarkably, the Bitcoin whitepaper gave it [little attention](https://nakamotoinstitute.org/library/bitcoin/#proof-of-work).
Other than the DAA, the whitepaper also underspecified the tie-breaking mechanism.
The ["first seen" tie-breaker rule](https://nakamotoinstitute.org/library/bitcoin/#network) temporarily breaks the objectivity of Nakamoto Consensus during orphan races, as we will discuss below ([Tie Breaker Rule](#tie-breaker-rule)).

##### Timestamp Manipulation

Block timestamps are self-reported by miners and only loosely constrained by consensus rules.
A block's timestamp must be greater than the median of the previous 11 blocks ("median time past", or MTP), and must not exceed a node-local future time limit (FTL).
Today nodes reject blocks with timestamps [more than 2 hours ahead of the node's network-adjusted time](https://gitlab.com/bitcoin-cash-node/bitcoin-cash-node/-/blob/v29.2.0/src/validation.cpp); this proposal lowers the limit to 12 minutes ahead of the node's own clock, as described in [Future Time Limit and Network-Adjusted Time](#future-time-limit-and-network-adjusted-time).

Within these bounds, miners can report inaccurate timestamps without violating consensus.

This matters because the DAA uses block timestamps as its only input.
A miner who consistently reports timestamps earlier than real time can make blocks appear to arrive faster than they actually did, causing the DAA to raise difficulty unnecessarily.
Conversely, a miner reporting late timestamps can make blocks appear slower, causing the DAA to lower difficulty.

There has been [independent research](https://github.com/zawy12/difficulty-algorithms/issues/30) on the subject.
Among its recommendations are that nodes read time from their own clock only and that the FTL be much smaller; this proposal adopts the first, and lowers the FTL tenfold in seconds though not in block intervals.

The MTP rule (median of previous 11 blocks) remains unchanged in block count.
With 1-minute blocks, MTP spans approximately 10 minutes of wall-clock time rather than 100 minutes (11 blocks, 10 intervals).
A majority attacker setting timestamps to MTP+1 second advances MTP by approximately 1 second per 6 blocks.
With 10-minute blocks this means ~1 second per hour; with 1-minute blocks, ~10 seconds per hour.
This "frozen clock" edge case remains regardless of target block time, though faster blocks make the frozen clock advance slightly faster.
Also, faster blocks increase the number of opportunities (per hour) for honest miners to set the clock right.

The ceiling drops with the FTL.
With timestamps in order, MTP is the 6th-newest of 11, so it trails the newest block's timestamp by five block intervals.
If every block is stamped at the FTL (all hashpower, or a majority that builds only on its own blocks), MTP settles about five intervals behind the FTL:

| | Today (10-minute blocks) | CHIP (1-minute blocks) |
|---|---|---|
| FTL, ahead of the clock the node checks against | 120 min | 12 min |
| Five block intervals | ~50 min | ~5 min |
| MTP ahead of real time, every block stamped at FTL | 120 − 50 = ~70 min | 12 − 5 = ~7 min |
| Most MTP can lead the clock the node checks against | 120 min | 12 min |

The last row is the hard bound: MTP is one of the accepted timestamps and none of them exceeded the FTL when accepted.
Reaching it takes six blocks stamped at the FTL arriving together.
The one exception is a lead inherited at activation, or seen by a node whose clock stepped back, which can only drain ([the transition floor](#future-time-limit-and-network-adjusted-time)).
The effect on the DAA is discussed in [Timewarp Attacks](#timewarp-attacks).

##### Future Time Limit and Network-Adjusted Time

The two bounds on a block's timestamp are not the same kind of quantity.
The lower bound, median-time-past (MTP), is chain-derived: every node holding the same blocks computes the same value and rejects the same blocks as too old.
The upper bound, the future time limit (FTL), is node-local, and therefore subjective.

**Today.**
The FTL is the node's network-adjusted time plus a fixed two-hour margin ([`MAX_FUTURE_BLOCK_TIME`](https://gitlab.com/bitcoin-cash-node/bitcoin-cash-node/-/blob/v29.2.0/src/chain.h)), applied in [contextual header validation](https://gitlab.com/bitcoin-cash-node/bitcoin-cash-node/-/blob/v29.2.0/src/validation.cpp).
Network-adjusted time is the node's local clock plus an offset learned from its peers, capped at 70 minutes by default.
The offset is the median of the differences between the times peers report at handshake and the node's own clock, sampled only from connections the node itself initiated ([outbound only since 2021](https://gitlab.com/bitcoin-cash-node/bitcoin-cash-node/-/commit/99146608de09e5208ca1811a3b06bd1fd141b288)) and frozen once the sample collection is full, within a day of startup, so it can be moved only early in a node's uptime and only by peers the node dials.
A correctly-clocked node at the maximum positive offset accepts timestamps up to 120 + 70 = 190 minutes ahead of true time, and two correctly-clocked nodes may hold FTLs up to 2 × 70 = 140 minutes apart, which exceeds the two-hour margin itself.
Since the FTL decides whether an otherwise valid block is acceptable, that is a disagreement about acceptance — weakly subjective, not a validity fork — and one that a third party can induce ([Timejacking Attack](#timejacking-attack)).

**Under this proposal.**
From the block after activation the limit is `now + 720`, where `now` is the node's own clock in seconds; peer reports do not enter it.
Reading the clock without a peer adjustment does not wait for activation: it applies to the two-hour limit as soon as a node runs the release that implements it.
The rule, its transition floor and its tests are specified in [Future Time Limit and Network-Adjusted Time](./readme.md#future-time-limit-and-network-adjusted-time).
Three consequences matter for security.

*Peers cannot move the bound.*
The FTL is still node-local, so the subjectivity remains, but correctly-clocked nodes now differ only by their own clock error instead of by up to 140 minutes, and no peer can widen the difference.
This removes timejacking through adjusted time.

*The band for forward timestamps shrinks tenfold*, and with it everything that depends on it:

| Forward timestamps can... | Today (10-minute blocks) | CHIP (1-minute blocks) |
|---|---|---|
| stamp a block ahead of a node's clock by | 7,200 s (of its network-adjusted time) | 720 s |
| hold MTP ahead of real time, if every block is stamped at the FTL ([Timestamp Manipulation](#timestamp-manipulation)), by | ~70 min, at most 120 min | ~7 min, at most 12 min |
| release a time-mode lock before the time it names, in the same case, by | ~60–70 min, under 120 min | ~6–7 min, under 12 min |
| lower the next block's difficulty with one timestamp ([Timewarp Attacks](#timewarp-attacks)) by | 2.85% | 0.29% |

A time-mode lock releases once MTP passes it and is mined about one block interval later, so the lead given to MTP, less that interval, is how early a lock can be forced.
Measured in block intervals the limit is unchanged: 7,200 s is twelve 10-minute intervals and 720 s is twelve 1-minute intervals.

*Accurate time becomes a requirement.*
A node whose clock is more than 720 seconds slow refuses the newest blocks and cannot mine until its clock is corrected; today that takes a clock about two hours slow.
The refused headers are valid and become acceptable once the clock catches up, so the node must not penalize the peers that relay them ([Timejacking Attack](#timejacking-attack)).
In the other direction, a miner whose block is stamped more than 720 seconds ahead of other nodes' clocks has it refused until their clocks pass it.
Measured on mainnet, honest timestamps stay well inside the limit: of 77,002 blocks (heights 900,229 to 977,438), two were stamped more than 720 seconds ahead of the time a node first accepted them (+780 s and +1,850 s), and the next furthest was +461 s, leaving 720 − 461 = 259 seconds of margin for clock disagreement.

<p align="center"><img src="extras/ftl/receive_times_fwd_hist.png" width="800"></img></p>

**Figure:** Block timestamp minus the time a node first accepted the block, for 77,002 mainnet blocks, in 60-second baskets on a log scale; the red step is the number of blocks at or above each basket.
The shaded region is beyond 720 seconds and holds the two blocks the new limit would have refused.
Data and script: [extras/ftl](./extras/ftl).

**The transition floor.**
The median can already be more than 720 seconds ahead of a node's clock: before activation blocks stamped at the old limit can put it up to 7,200 seconds ahead, and a node's clock may step back.
A hard limit would then leave no valid timestamp, because a header must post-date the median, and the chain would halt until the clock caught up.
In that case exactly one timestamp is valid, `mtp_prev + 1`.
The chain can still be extended, and each block raises the median by at most one second while the clock advances by the block's solve time, so the lead falls by the solve time less one second per block: at 1-minute blocks a lead of 7,200 seconds is back under 720 after about (7,200 − 720) × 60/59 ≈ 6,590 seconds, about 110 minutes.
A miner cannot use the floor to walk the limit forward, because the lead grows only if blocks arrive faster than one per second, sixty times the target rate.

A bound relative to the median does not have this property.
Zcash's February 2020 release ([zcashd v2.1.1-1](https://github.com/zcash/zcash/blob/master/doc/release-notes/release-notes-2.1.1-1.md)) set the maximum peer time adjustment to zero by default (at most 25 minutes if enabled) and added a consensus rule that a block's timestamp be no more than 90 minutes after the previous block's MTP, alongside the existing two-hour limit, which that release checked against adjusted time and so, by default, against the local clock.
A bound of the form MTP + δ moves with the median and sets no ceiling of its own; the ceiling that remains is the clock-relative one, which Zcash kept at two hours ([zawy12](https://github.com/zawy12/difficulty-algorithms/issues/30) lists the consequence for Zcash's difficulty algorithm as "Zcash's FTL based on MTP attack").
Used as this rule's transition floor, MTP + δ would let the lead grow by δ minus the solve time on every block, so any δ above the block interval walks it forward.
The floor here admits only `mtp_prev + 1`, so it can drain a lead but not build one.
Pushing the median forward is still possible under both rules, up to the clock-relative ceiling: two hours there, 12 minutes here.

##### Difficulty Adjustment Algorithm (DAA)

The original Bitcoin DAA adjusts difficulty every 2016 blocks based on how long those blocks took to produce.
If 2016 blocks took longer than two weeks, difficulty decreases; if faster, it increases.
This design assumes hashpower changes slowly and that Bitcoin would remain the dominant (or only) SHA256d chain.

These assumptions proved problematic.
The two-week window responds slowly to rapid hashpower changes, creating periods of abnormally fast or slow blocks.
Additionally, sampling only at 2016-block intervals creates perverse incentives: miners can manipulate the single timestamp that determines the next adjustment.
This is made worse by the fact that the intervals are non-overlapping: the next interval's starting point is the block *after* the previous interval's endpoint, so miners can manipulate both start and end points.
More critically, a slow DAA creates a feedback loop for minority chains.

Perhaps this was intentional, since Satoshi's own writings reinforced the "one chain" philosophy.
Later, Bitcoin maximalists showed hostility to the idea of other blockchains using SHA256d, seeing potential competition as an existential threat and encouraging "altcoins" to use other algorithms.
This hostility was misplaced.
There is fundamentally nothing wrong with multiple buyers purchasing a commodity from the same producers; it could only help grow and sustain the mining industry Bitcoin depends on for security.
Likewise, multiple commodity marketplaces could only help price discovery and stability.
Each blockchain is both a buyer of hashes and a marketplace on which the exchange takes place.

The perceived threat from competing SHA256d chains stems from Bitcoin's own DAA limitations, not from the existence of competition itself.
A well-designed DAA can gracefully handle hashpower fluctuations regardless of their source.
Rather than treating other SHA256d chains as threats to be discouraged, Bitcoin could have reconsidered its own DAA.

There has been [independent research](https://github.com/zawy12/difficulty-algorithms/issues/76) on the subject, and with the ASERT algorithm introduced in 2020, Bitcoin Cash has settled on a well-performing DAA and closed the gap.
Academic research ([Kawaguchi](https://papers.ssrn.com/sol3/papers.cfm?abstract_id=3974376)) has since demonstrated that BCH's ASERT DAA actually benefits BTC as well, by helping stabilize BTC block times.

ASERT's difficulty calculation depends on the difference between actual and scheduled timestamps, measured in seconds.
The half-life is also specified in seconds.
Neither parameter depends on block count; they depend on wall-clock time.
Reducing block time to 1 minute increases block frequency but does not change the difficulty response to a given timestamp deviation.

##### Tie Breaker Rule

If two chain tips have the exact same height and chainwork, which tip should be favored?
As described in the [Bitcoin whitepaper](https://nakamotoinstitute.org/library/bitcoin/#network), nodes will stick to the "first seen" tip, which is subjective: each node's view depends on which block it received first.
It follows that in the case of orphan races, a miner will favor his own local tip even if globally that tip was slightly late.
Only when the next block is found will there be an objective measure giving more weight to one tip, and even the losing miner, if honest and rational, is expected to accept defeat and switch over.
This dynamic is why orphan rates matter: each orphan race represents a period where the network temporarily lacked consensus on the correct tip.

But what if, shortly after, the other tip becomes extended, too?
There is some probability of this happening by accident, or intentionally if the losing miner refuses to concede.
Either way, the competing tips are now again tied as far as Nakamoto Consensus is concerned.

The original client prefers whichever tip *most recently* held the lead.
During a prolonged tie, the favored tip flip-flops with each new block as first one side then the other briefly pulls ahead.
Because mining is a random process, a single sample (1 block) cannot reliably indicate which tip has more hashpower.
Even a minority tip could plausibly get lucky with 1 block.

Block arrival times are an *indirect* measure of real hashpower, which [Jameson Lopp has written about](https://blog.lopp.net/hunting-the-real-bitcoin-network-hashrate/) in depth.
Normally this will resolve quickly, and after a 2-block advantage it will be clear which tip has majority support.
It could take longer only at some extreme where two pools decide to engage in a hash war and where other pools will flip-flop to automatically back whoever is in the lead.
Normally, there is no incentive to attempt this because the expected payoff is negative even for a winning contender.

In any case, the hash war will be resolved and there will be an objectively correct tip.
A node that has been offline and comes back after any such war will have a clear view of who won it and cannot be confused by being shown the loser's tip.

Changing target block time does not affect this mechanism, although it increases the probability of ties naturally occurring (increased orphan rate).
The first-seen rule is an assumption the rest of this analysis relies on, and it is worth stating as one.
It is miner's policy rather than consensus: a node can adopt a different same-height rule without becoming invalid.
Every result in this document that turns on who wins a shallow race — the orphan-race escalation table, partition detection, the parking and finalization thresholds — assumes first-seen.
Under the block-reward regime that assumption is safe, because tie-breaking cannot affect revenue when all blocks are worth the same.
It is not safe once block values diverge; see [The Fee-Dominant Regime](#the-fee-dominant-regime-undercutting-and-tie-breaking).

#### Orphan Races

When two miners find valid blocks at nearly the same time, the network temporarily has two competing tips.
This is called an "orphan race", though "stale block race" is more precise: the losing block is not truly orphaned but held in reserve in case it catches up.
Due to the above tie-breaker rule, the block that propagates to majority hashpower first typically wins, and the other block is abandoned.

Orphan rate measures how frequently this occurs: the fraction of valid blocks that end up abandoned rather than included in the longest chain.
It represents wasted work (miners spent resources on blocks that contributed nothing to the chain) and temporary consensus divergence (the network briefly disagreed on the correct tip).
The losing miner will have spent sufficient chainwork to produce a block (cost) but will have failed to "sell" it to the network (missed revenue), and so his work goes to waste.

The orphan rate depends on the ratio of block propagation time to block interval.
If blocks propagate nearly instantly relative to the block interval, orphan races are rare.
If propagation takes a significant fraction of the block interval, races become common.

Orphan rate does not directly affect security against deliberate attacks.
An attacker performing a double spend attack faces the same probabilistic calculations regardless of the orphan rate among honest miners.
Selfish mining relies on a miner intentionally delaying his own block to cause other miners to waste work, skewing relative profitability to gain an advantage over the competition.
He can delay the block to achieve the same percentage of waste to others regardless of target block time, and his success probability is governed by his relative share of hashpower, not the natural orphan rate.

For 10-minute blocks with sub-second propagation (achievable with modern relay protocols), the orphan rate is negligible.
For 1-minute blocks with the same propagation time, the propagation time becomes a larger fraction of the interval, increasing the natural orphan rate.

However, "propagation time" is not a fixed constant.
It depends on block size, network topology, and relay protocol efficiency.
With 1-minute blocks at 1/10th the size, raw data transmission time scales down almost proportionally.
Modern relay protocols (compact blocks, Graphene) further reduce propagation time by transmitting only transaction references rather than full transaction data, since most transactions are already in recipients' mempools.

What does not change is the ping (network latency), and with 1/10th block time the ping will have a 10x larger influence on the orphan rate.
Our analysis suggests that orphan rates below 2% are achievable with 1-minute blocks under realistic conditions.
This is within tolerable bounds: miners absorb a modest increase in variance, and the network maintains effective consensus.

What the orphan rate affects is fairness of payouts (not everyone gets paid the same for the same work produced) and user experience (occasional confirmation reversals during races).
However, since both competing blocks are typically built from the same mempool, a user's transaction will usually be confirmed at the same height regardless of which block wins the race.
At sub-2% rates, these effects remain modest and do not materially impact network operation.
The impact on mining profitability and risk to decentralization is discussed in [Mining Centralization Risk](./readme.md#mining-centralization-risk) and its [Tolerable Orphan Rate](./readme.md#tolerable-orphan-rate) analysis, and the impact of selfish mining is discussed below.

### Nakamoto Consensus Modifications in Bitcoin Cash

In [Bitcoin ABC v0.18.5 (Nov 2018)](https://www.reddit.com/r/btc/comments/9yy7e6/bitcoin_abc_0185_has_been_released_this_release/), anticipating the BCH/BSV hard fork and facing the threat of hostile BSV miners, the former ABC team introduced ["parking"](https://gitlab.com/bitcoin-cash-node/bitcoin-cash-node/-/commit/321b2b6363c2df70c7427bd1618fdfbe2de81b2d) and ["finalization"](https://gitlab.com/bitcoin-cash-node/bitcoin-cash-node/-/commit/917d65774c40c6bfad500a660e581c8ea5e20df0) as defense mechanisms against deep reorganizations.

Below we will see how parking makes deep double-spend attacks harder and forces quicker resolution of hash wars while keeping the outcome resolvable by chainwork once the race ends, even though it changes the "longest chain" rule. Parking is weakly subjective in the sense the [Specification](./readme.md#normative-consensus-rules) defines: nodes may transiently disagree without either being wrong.
Finalization puts a constraint on the duration of a hash war and introduces [weak subjectivity](https://blog.ethereum.org/2014/11/25/proof-stake-learned-love-weak-subjectivity): an offline node catching up will stick to the first-seen checkpoint even if the other tip accumulates more chainwork.

##### Block Parking

When a node receives a block that would cause a reorganization deeper than one block, the node "parks" the incoming block, holding it in a special state rather than immediately switching to it.

The numbers here are today's 600-tick schedule; the post-activation equivalents (8 blocks to the first whole-block penalty, 40 to the 2x lock-in) are in [Block Parking Interaction With Faster Blocks](#block-parking-interaction-with-faster-blocks).

For shallow reorgs the unparking penalty is deliberately small: at depth 2 a competing chain needs half a block of extra work to unpark (depth 1 is never parked), and at depth 3 one full block, so normal reorg dynamics still apply.
These amounts are measured in the defending chain's recent block work; since the unpark check is a strict inequality over continuously-varying chainwork, a competing tip whose blocks carry slightly more work than the defending chain's, from faster solvetimes or timestamp drift under ASERT, can clear the depth-3 threshold with one block less, making it one or two blocks of extra work in practice.
This shallow tier is a re-expression of the legacy first-seen behavior through the parking formulation: a competing same-height tip cannot displace the defending tip on a luckier hash, it must out-work it by half a block, so it always needs the extra block that first-seen would have required.
It is not designed as a defense against fee-based tie-breaking, and no analysis here establishes that it functions as one; that surface is discussed in [The Fee-Dominant Regime](#the-fee-dominant-regime-undercutting-and-tie-breaking).

The critical threshold is at depth 4 (2,400 ticks).
Once a competing chain would cause a reorg of 4 or more blocks, the unparking penalty jumps dramatically: the parked chain must exceed twice the defending tip's work since the fork point.
This is primarily designed to defend against secret mining attacks, where an attacker builds a hidden chain and broadcasts it later to perform a double spend or sniping attack.
In that scenario, the parking mechanism forces the attacker to demonstrate overwhelming hashpower and chainwork, raising the stakes for his attack.

**Table:** Today's penalty, 600-tick schedule

Defender work | Required work | Lead to unpark (block count)
-- | -- | --
1.0 | 1.5 | +1
2.0 | 2.5 | +1
3.0 | 4.0 | +2 (+1 if drift favors the challenger)
4.0 | 8.0 | +5 (+4 if drift favors the challenger)
N (N ≥ 4) | 2N | +(N + 1) (+N if drift favors the challenger)

where considered work is accumulated since the common block.
Depth 1 is never parked (the trigger is block-count, depth ≥ 2); its row is given for completeness.

At depths 3 and above the required work sits exactly on a whole-block boundary, so DAA drift between the two tips decides between the listed extremes; the effect is fractionally small at shallow depths and grows with N.

The trade-off, inherent to parking and therefore unchanged by faster blocks, is that maintaining a parked network split becomes cheaper relative to a network without parking: two sets of nodes each penalize the other's tip, so only ~33% hashpower is needed to sustain an already-established split.
Initiating one remains a near-majority effort, effectively a tip rewrite of the public chain, though at shallow parking depths a minority miner could occasionally luck through.

###### Orphan Race Escalation to Parking

Under default node policy, an orphan race cannot accidentally escalate to depth 4.
When one side breaks a tie by finding a block, the other side sees a chain with more work, auto-unparks it, and switches.
The losing miner accepts defeat and mines on the winning tip like everyone else.

For the race to continue, the losing side must *deliberately refuse to yield to a higher chainwork tip*, ignoring default policy and continuing to mine their own tip despite seeing a valid heavier chain.
The defender, too, must *deliberately refuse to yield*, because the default policy would switch him to the attacker's winning tip.
This scenario is not accidental behavior; it requires intent to fight, from at least two parties.
Others will automatically flip-flop to help whichever tip is in the lead.

Consider what it takes to reach the lock-in depth:

| Step | Chain A | Chain B | Lead | What must happen to continue |
|------|---------|---------|------|------------------------------|
| 1 | 101 | 101 | Tie | — |
| 2 | 102 | 101 | A +1 | B must ignore A's lead, keep mining |
| 3 | 102 | 102 | Tie | — |
| 4 | 102 | 103 | B +1 | A must ignore B's lead, keep mining |
| 5 | 103 | 103 | Tie | — |
| 6 | 104 | 103 | A +1 | B must ignore A's lead, keep mining |
| 7 | 104 | 104 | Tie | Depth 4 reached, parking lock-in |

Each "must ignore" step is a deliberate choice to deviate from default policy and refuse to yield to the heavier chain.

Crucially, *both sides* must have intent to fight.
If either party follows default policy and accepts a +1 loss, the race ends immediately.
The decision to fight precedes the parking mechanism: parking doesn't cause the conflict, it just determines how the conflict plays out once depth 4 is reached.

Once the divergence is deep enough that the penalty reaches a whole block, a single extra block is decisive — the winner's raw +1 is worth +2 effective, because the loser must exceed a full block to answer.
On the 600-tick schedule that first happens at depth 3.
If the whole network is divided into two blocs of equal hashpower (50:50), the probability of winning each required coin flip up to the lock-in at depth 4 is (nominal, assuming equal per-block work across both tips):

    P(lock-in) = 0.5^3 = 12.5%

Once lock-in occurs, the network splits:

- **A's followers**: Stick to chain A, see chain B as parked
- **B's followers**: Stick to chain B, see chain A as parked
- **Observers**: Stick with the first side to reach 4 blocks

From here on, the losing side would have to double their hashpower to have any chance of flipping the observers.
Instead of 51:49 they'd need 67:33.
This protects the network from both double-spend attacks (secret mining) on 4 or more confirmations and sniping attacks (overt hash war).
Sniping attacks could still happen, but are practically forced to be resolved before today's lock-in at 4 confirmations, meaning less disruption to the network.

It does not change security against a 51% attack intended to censor the network, because in that scenario the defense is not tied to a particular block: censored miners can extend the attacker's chain while attempting to include their own transactions.
In later sections, we will examine these attack scenarios with more detail.

###### Block Parking Interaction With Faster Blocks

The CHIP replaces the count-keyed tiers with one ratio of the defending tip's work since the fork point, `D`: a parked chain is accepted only if its work over the same span exceeds `D + (D >> 3)` while the divergence is shallower than 2,400 ticks, and `2D` from 2,400 ticks on (specified in [Block Parking and Unparking](./readme.md#block-parking-and-unparking)).
The trigger is unchanged and stays block-count based: any block that would reorganize more than one block of the active tip is parked, at any interval.

Because 2,400 ticks is exactly four 10-minute block-equivalents, the 2x lock-in stays at ~40 minutes of wall-clock time, and it now spans 40 blocks instead of 4.
Below the lock-in the two rules differ:

| | Today (10-minute blocks) | CHIP (1-minute blocks) |
|---|---|---|
| Extra work required below the lock-in | 25%, 33% of `D` at depths 2, 3 (depth 1 is not parked) | 12.5% of `D` at every parked depth |
| Lead required below the lock-in, at depth `m` blocks | 1 block at depth 2, 2 blocks at depth 3 | `1 + floor(m / 8)` blocks: 1 at depths 2–7, rising to 5 at depths 32–39 |
| First depth at which a one-block lead no longer suffices | 3 blocks (30 minutes) | 8 blocks (8 minutes) |
| Lead required at the lock-in | 5 blocks at depth 4 | 41 blocks at depth 40 |
| Even-money share below the lock-in | 4/9 (44.4%) at depth 2, 3/7 (42.9%) at depth 3 | 8/17 (47.1%) at every parked depth |
| Even-money share from the lock-in | 1/3 | 1/3 |

Leads assume equal work per block and count the strict inequality.

<p align="center"><img src="img/parking_required_multiple.png" width="800"></img></p>

**Figure:** Work a parked chain must show, as a multiple of the defending work `D`, by divergence depth. Today's rule is defined only at whole 10-minute blocks (the dots). The line between the dots is a drawing aid.

Below the lock-in the CHIP asks a competing chain for less extra work than today's rule does, both as a fraction of `D` and in absolute terms.
At the same wall-clock depth:

| Divergence | Today: lead required | CHIP: lead required |
|---|---|---|
| 10 minutes | 1 block (10 minutes of work; a depth-1 tie, not parked) | 2 blocks (2 minutes of work) |
| 20 minutes | 1 block (10 minutes of work) | 3 blocks (3 minutes of work) |
| 30 minutes | 2 blocks (20 minutes of work) | 4 blocks (4 minutes of work) |
| 40 minutes | 5 blocks (50 minutes of work) | 41 blocks (41 minutes of work) |

A reorg shallower than the lock-in is therefore easier to complete than today for a chain that is ahead on work, which is what lets short partitions heal (see [Network Partitions](#network-partitions)); deep-reorg protection starts at the same 40 minutes.

The even-money share is `1 / (2 + P/D)`: while the weaker side holds at least that share of the hashpower, neither side out-works the other's penalty in expectation.
It is a ratio on expected rates, not an attack-success probability; the probabilities are in [Security Against Parking Chain Split](#security-against-parking-chain-split) and [Partition Healing Model](#partition-healing-model).
The 1/3 at the lock-in follows from the 2x requirement alone and does not depend on block time.

Accidental escalation becomes far less likely.
The race stays a coin flip only while a single block still settles it: at a mutual tie at depth `d`, one side mining one more block displaces the other iff `(d + 1) * W > d * W + P(d)`, i.e. iff `P(d) < W`. The penalty first reaches a whole block of work at `d = 3` today and `d = 8` under the CHIP, so those are the depths at which one block stops sufficing. Reaching a mutual tie at depth `d` takes `d - 1` deliberate refusals, so at equal hashpower the chance of arriving at that depth with the tie still live is `0.5^2 = 25%` today against `0.5^7 ≈ 0.78%` under the CHIP, a factor of 32. Today the lock-in is one block past the first bite (`0.5^3 = 12.5%`); under the CHIP it is 32 blocks past it, so 0.78% bounds the chance of an accidental escalation rather than stating it.
These figures are conditional on the two sides being evenly matched and both deliberately refusing to yield; compounded with the worst-case ~2% rate at which the initial 1-deep tie arises, an even split gives fewer than one such escalation per 6,400 blocks (`0.02 × 1/128`), and a less even split fewer still.

That 12.5% of extra work also keeps the shallowest parked divergence, a depth-2 tie, settled by a whole block rather than by difficulty drift.
An equal-height competitor would need 12.5% more work per block, which under ASERT takes `halflife × log2(1.125)` = 29,363 seconds (~8.2 hours) of timestamp deviation between the tips, while the future time limit is 720 seconds and the [readme](./readme.md#block-parking-and-unparking) puts a branch's reachable advance at 1,050 seconds.
At depths that are a multiple of 8 blocks the threshold lands exactly on a whole block of work, as today's does at depth 3, and at depths 25 and 33 it lies within 0.5% of one (0.45% and 0.34% more work per block, about 1,110 and 841 seconds of deviation); there a difficulty difference within or just beyond the reachable window can decide between a lead of `floor(m / 8)` and `floor(m / 8) + 1` blocks.

The deliberate-action requirement is unchanged: a split still needs at least two parties refusing to yield to a heavier tip.
The tenfold-finer block cadence gives operators ten times more samples of each competing tip per unit time, so a forming split is spotted sooner and its hashpower balance read with greater statistical certainty.

##### Block Finalization

Complementing the parking mechanism, Bitcoin Cash nodes also enforce "finalization" of deeply-buried blocks.
Once a block is sufficiently buried (depth 10 today) and sufficiently old (2 hours today), it becomes finalized: the node will reject any chain that does not include this block, regardless of how much chainwork the competing chain has accumulated.

Finalization requires both conditions at once: a block finalizes only once it is buried to the depth threshold AND has aged past `-finalizationdelay` seconds.
The age is measured from each node's local "header received" timestamp, so it is slightly different on every node and is not a consensus value.
On each new block connection the node finalizes the most recent ancestor satisfying both gates, so the effective trigger time is `max(time-to-depth, finalizationdelay)`.
On Bitcoin Cash, `-finalizationdelay` defaults to 120 minutes.
When blocks arrive at or above target cadence, the depth threshold is reached before 120 minutes elapse, so the aging gate binds and finalization occurs at ~120 minutes.
When blocks arrive below target cadence, reaching the depth threshold itself takes longer than 120 minutes, so the depth gate binds and the finalized block carries chainwork accumulated over more than 120 minutes.

This creates an absolute defense against deep reorganizations.
Even an attacker with overwhelming hashpower cannot rewrite history beyond the finalization depth without convincing node operators to manually invalidate finalized blocks.

The mechanism transforms PoW security for confirmed transactions: instead of probabilistic security that improves with depth but never reaches 100%, finalization provides a hard cutoff after which transactions are irreversible by pure hashpower alone.

This is the "weak subjectivity" trade-off: nodes that have been online and following the chain have a shared view of which blocks are finalized, but a node that has been offline for an extended period must trust external sources to identify the correct chain tip before syncing.
In practice, the P2P network will not relay blocks invalidated by finalization, so a node coming online will not see them.
It would take a malicious node feeding it blocks from a 10-deep fork to confuse it and get it stuck on that fork.

The aging gate reinforces this online/offline distinction at the implementation level.
Header-received times are tracked in memory and are not persisted, so blocks loaded from disk after a restart carry a receive time of zero and are treated as already aged; the 120-minute delay is therefore a node startup grace period rather than per-block re-aging.
Nothing finalizes during the first 120 minutes of uptime, after which a loaded block's zero receive time makes it eligible immediately, so finalization resumes on the next connected block.
During that window the node must simply not be fed an invalidated fork in the first place, since there is no fresh aging signal to identify one.
This is consistent with the weak-subjectivity model: an interrupted node must re-establish its view rather than trusting an aging timer it never actually observed.

The time window between parking lock-in (~40 minutes) and automatic finalization (~120 minutes by the aging gate) gives node operators time to coordinate a response to sustained attacks.
In a hash war scenario, operators can manually finalize their tip early, ensuring any attempted network split fails and the attacker is left on a stranded chain.

###### Block Finalization Interaction With Faster Blocks

Parking and finalization thresholds are re-expressed in ticks rather than kept at a fixed block count; the unparking rule is described in the parking section above.
The finalization depth threshold scales from 10 to 100 blocks to preserve the minimum-depth floor, while the aging gate stays fixed at 120 minutes.

| Mechanism | Current | Proposed | Wall-clock time |
|-----------|---------|----------|-----------------|
| Parking lock-in | 4 blocks (2,400 ticks) | 40 one-minute blocks (2,400 ticks) | ~40 min (unchanged) |
| Finalization minimum-depth floor | 10 blocks | 100 blocks | ~100 min (just under aging gate) |
| Finalization aging gate | 120 min | 120 min | ~120 min (normal binding gate) |

Rescaling the depth floor to 100 blocks keeps it at ~100 minutes of chainwork, just under the 120-minute aging gate, so the two gates remain well-matched as they are today and the minimum chainwork requirement for finalization is preserved.
Holding the aging gate at 120 minutes preserves the wall-clock response window for human intervention in both regimes; a surge of hashpower cannot accelerate finalization.

For what a service should do with these gates, see [Recommendation for Exchanges](#recommendation-for-exchanges).

### Attack Scenarios on Bitcoin Cash Consensus

Here we will go over particular attack scenarios on Bitcoin Cash Consensus (Nakamoto Consensus with BCH-specific modifications), and examine any impact faster blocks may have on:

- Security Against 51% Attack
- Security Against Finalization Chain Split
- Security Against Parking Chain Split
- Security Against Targeted Tip Rewrite (Sniping)
- Security Against Double-Spend Attack
- Selfish Mining
- The Fee-Dominant Regime (Undercutting and Tie-Breaking)
- Timewarp Attacks
- Timejacking Attack

#### Security Against 51% Attack

A sustained 51% attack, whether for censorship or network disruption, is a continuous hashrate race.
The attacker must outpace honest miners indefinitely, and the cost is determined by the ongoing expenditure required to maintain majority hashrate.
Chainwork per unit time and coinbase per unit time are both constant, so the economics are unchanged: the attacker still commands the same hashrate, consumes the same energy, and holds a 51% chance of winning the next block regardless of target solvetime.
The chainwork simply arrives in smaller chunks.

The asymmetry that keeps this from being trivially fatal to the network is that honest miners can always abandon a losing tip, recover their transactions, and leap to the attacker's chain, restarting the race from whatever height the attacker reached.
The attacker gains no permanent advantage from the defenders' pause; it evaporates the moment they switch.
However, without finalization the asymmetry would not matter: a defender who abandons the attacker's chain merely restarts a race he will lose again, and again, as long as the attacker maintains 51%.
Parking and finalization convert the marathon into a series of independent sprints, each run to the finalization depth (10 blocks, or 100 at one-minute cadence) behind a parking lock-in.
It is finalization that makes each won sprint permanent, and parking that shapes the odds of winning one in the first place.
A defender who reaches the parking lock-in first imposes a chainwork handicap on the attacker's chain for the remainder of the race, tilting a near-even contest toward the defender.

A block that has passed both the depth and aging gates cannot be removed by any amount of hashpower, so the finalization frontier ratchets permanently forward with every sprint the defenders win, while every sprint they lose merely costs them another attempt.
Censorship on a finalized chain is therefore not an indefinite embargo but a rate limit: the attacker must win every race to hold the frontier back, while the defenders need only win occasionally to keep their transactions trickling into finalized state.

The cost and duration of each sprint are unchanged by faster blocks: reaching the parking lock-in costs the same 2,400 ticks of chainwork, and the run to finalization is bounded by the same ~120-minute aging gate.
What changes is the race below the lock-in, and both changes favor the side with more hashpower, which in this scenario is the attacker.
The race now spans 40 one-minute blocks instead of 4 ten-minute blocks, so a defender with less than half the hashpower reaches the lock-in first on a lucky streak less often than today.
A defender who does lead imposes a smaller handicap: the trailing chain needs 12.5% more work, against 25% or 33% today, so holding the lead in expectation takes 8/17 (47.1%) of the hashpower, against 4/9 and 3/7 at today's depths 2 and 3.
From the lock-in the handicap is the same 2x as today, and holding takes the same 1/3.
Defenders therefore win fewer sprints than today, and under a sustained majority attack the finalization frontier advances more slowly.

#### Security Against Finalization Chain Split

The block parking and finalization features protect the network from deep reorgs, but finalization created an attack vector which could split the network.
Suppose an attacker mines a secret tip and then times the release to coincide with the honest tip trying to finalize a different key block, marked with * in the diagram below.

         /-[*1]-[2]-[3]-[4]-[5]-[6]-[7]-[8]-[9]-[10]-[11]  attacker (secret)
        /
    --[F0]-[*1]-[2]-[3]-[4]-[5]-[6]-[7]-[8]-[9]-[10]-[11]  honest

With rolling finalization, each new block can finalize an earlier block once that block satisfies both the depth and aging gates (~10 deep today, ~100 with 1-minute blocks, in both cases past 120 minutes old).
The attacker must release his chain at precisely the moment when some nodes have seen the latest honest block, while other nodes haven't yet.
This is a split-second window: the propagation time of a single block.
If the attacker mistimes it:

- Too early: the entire network abandons its 10 blocks, switches to the attacker's chain (more work), and finalizes it; the attacker recoups his cost but no split occurs.
- Too late: the entire network has seen the honest 11th block and finalized the key block before the attacker's chain; the attacker's chain is rejected and his work is wasted.

The aging gate does not by itself prevent this attack, because the attacker only needs his single divergent block to age, not the whole fork.
He can pre-broadcast that divergent block so it ages on the victim nodes, mine the remaining blocks in secret, and reveal them in bulk to force a switch that finalizes his aged divergent block.
This is why finalization cannot stand alone, and why parking is its necessary complement: the bulk reveal is a deep reorg, so it gets parked and must overcome roughly double the honest chainwork before any switch occurs at all.
It is the parking handicap, not the aging gate, that forces the ~25-block (or ~241-block) requirement analyzed below.

Soon after BCH's introduction of parking and finalization, [BitMEX Research (2018)](https://web.archive.org/web/20191118043247/https://blog.bitmex.com/bitcoin-cash-abcs-rolling-10-block-checkpoints/) recognized the trade-off: security against double-spend but introduction of a chain split attack vector.
Their analysis has an off-by-one error (they say "10 confirmations" and time the release at the 10th block since the split; the attacker needs the network's 11th block after the common block, the first that finalizes the divergent one), and they did not consider the impact of the parking mechanism, which shipped in the same release.
Their instant-finalization picture did match the software of the day: ABC 0.18.5 finalized on depth alone, so a bulk reveal could finalize blocks its victims had just received. The aging gate was added [three days after their article](https://gitlab.com/bitcoin-cash-node/bitcoin-cash-node/-/commit/9ae5bc6e796ce72f3b5c5e7da776e949f219403a), keyed on header-received time from the start, precisely to close that: a deep fork can no longer finalize what a node has not held for two hours.

Block parking penalizes the secret chain: the attacker's chain will be parked if it causes a deep reorg, requiring roughly double the work of the chain it would reorg.
At normal cadence the honest chain finalizes on the aging gate, by which point it holds ~12 blocks with a 10-minute target or ~120 with a 1-minute target since the fork.
To execute the attack, the attacker must therefore prepare approximately 25 blocks worth of chainwork, or ~241, within the ~2h window.
This requires roughly 67% of total network hashrate (approximately double the honest hashrate) for a 50% chance of preparing his secret chain on time, making the attack significantly harder than a standard 51% attack.

The attack remains impractical regardless of target block time: success requires overwhelming hashpower to even prepare, then requires split-second timing across a globally distributed network, and failure wastes ~2 hours of mining at double hashrate.

The dependence on an aged stub also gives defenders a simple local detection rule.
The attack requires the attacker's divergent block to have been seen and aged on the victim node, so a node that has observed no competing block at any not-yet-finalized height can conclude that no pre-seeded finalization chain is being staged against it.
The monitored window is just the blocks back to the current finalization point, since anything deeper is already finalized and cannot be the divergence point.
The early-seeded stub initially appears only as a one-block alternate, not a parked deep reorg, so the signal to watch for is any observed alternate block below the finalization horizon rather than a parking event.
Because a node already retains every header it has received, this check is entirely passive and local, requiring no external information.

#### Security Against Parking Chain Split

Similarly, an attacker could exploit the parking mechanism directly by timing the release of a chain against the honest tip.
The attack has two delivery modes — a bulk release after secret mining, and Stone's "fork matching" drip — but its hashpower economics always splits into two separate stages, initiation and maintenance, and faster blocks affect those two stages very differently.

**Bulk release.**
The attacker mines a secret chain in parallel with the honest chain and releases it at the moment the honest tip reaches the parking lock-in depth:

        /-[1]-[2]-[3]-[4]  attacker (secret)
       /
    --[0]-[1]-[2]-[3]-[4]  honest

After activation the same diagram reads 40 one-minute blocks instead of 4 ten-minute blocks: the fork point is identical, and the blocks stand for 2,400 ticks either way.

If the attacker mistimes the release, the consequences are asymmetric.

- Too early (before the honest tip has locked in): the network simply switches to the attacker's longer chain and no stable split forms; the attacker recovers at best the ordinary reward.
- Too late (after the honest tip has parked the attacker's chain): the reveal is ignored, and the attacker's work is stranded unless he pivots to a finalization chain split.

If the timing is right, the network splits: nodes that saw the attacker's tip block first stay with it, and the rest stay with the honest tip.
Each side parks the other and, at that depth, will not switch without double the other's accumulated work since the fork.
But the split is not yet permanent: if the attacker stops mining, the honest side eventually reaches double the parked chain's work, and nodes on the attacker's chain unpark the honest tip and switch, healing the split.
To make the split stick, the attacker must hold it until finalization — which is the point of the drip.

**Initiation is a majority-hashpower undertaking; maintenance is not.**
Two issues are routinely conflated in discussions of this attack.

To initiate the split the attacker must reach the parking lock-in depth at least tied with the honest tip: a race over 2,400 ticks of chainwork, which a sub-majority miner wins only by luck.
After activation that race runs 40 one-minute blocks instead of 4 ten-minute blocks at the same total chainwork, so the lucky streak is less likely and initiation gets harder, not cheaper.

Once the divergence has reached the 2,400-tick lock-in, the attacker's chain need only stay within the 2x tolerance: each side parks the other as long as neither falls below half the other's accumulated work since the fork.
This is a pure ratio, so the weaker side then needs at least a third of total hashpower to keep the stronger side parked in expectation.
That share is scale-invariant — it depends only on the 2x threshold, not on block count — so it is identical under 10-minute and 1-minute blocks.
The share is unchanged, but above it a split persists more reliably than today: with the lock-in 40 blocks deep, luck heals it less often (in the partition model at 120 minutes a 40% weaker side ends in conflicting finalization 83.62% of the time against 41.68% today; see [Partition Healing Model](#partition-healing-model)).
Below the lock-in the tolerance is tighter: the fork's nodes switch back once the honest chain leads by more than 12.5% of the fork's work (a lead of `1 + floor(m / 8)` blocks at fork depth `m`), so a shallow split is harder to hold than a deep one.

Thus the familiar summary, "the attacker's requirement drops from 51% to 33%," is only half the story: the ~33% applies to maintaining a split that already exists, while initiating one still costs near-majority hashpower, and under faster blocks that initiation is no cheaper and succeeds less often.

**Stone's fork matching.**
[Stone (2020)](https://github.com/bitcoin-unlimited/BUwiki/blob/master/autofinalization_parking.md) analyzed the drip variant, where the attacker feeds target nodes one block at a time.
The fork then appears as a live, ongoing race — two tips diverging block by block — rather than the sudden bulk reveal of a pre-mined secret chain, although the end state is still a deep divergence.
Stone's numbers are often quoted as support for the 33% figure, but they measure a different quantity: his success probability is end-to-end, folding initiation and maintenance into one number, and is computed for a depth-only finalization rule without the 120-minute aging gate.
It is therefore not the maintenance floor.
What his analysis does establish is that parking relaxes the race for a sustaining attacker: the parked fork may fall up to 2x behind without converting target nodes, and timing or ASERT-drift mishaps become tolerable.

The numbers below are results of a model, not properties of the rule.
The model is the drip followed block by block ([fork_matching.py](./extras/races/fork_matching.py), on the clock of [aging.py](./extras/races/aging.py)): each next block is the attacker's with probability `q`; the fork is dead when a main-chain block leaves it further behind than its own nodes tolerate; and the attacker succeeds when those nodes finalize the fork's first block, with 10 or 100 blocks on top of it and two hours after they received it.
It assumes constant hashpower shares and equal work per block, that the attacker's hashpower comes from outside (`--hash internal` for the other assumption), and that the abandonment test is keyed on the fork for both rules.
The attack starts when the attacker has found a block on the tip before the network has; until then there is no fork and nothing at stake, and when the network finds the next block first he simply mines on the new tip. The figures are therefore his chance from the moment he holds that first block. (Counted from the tip instead, each is multiplied by `q`.)
As in Stone's model, main-chain nodes never see the fork and blocks propagate at once. So "success" above half the hashpower, where the fork soon out-works the main chain, means the fork was finalized by its nodes, not that the network stayed split: nodes that saw both chains would simply follow the fork.

| | 10-minute blocks, no parking | Today's rule | 1-minute blocks, no parking | CHIP's rule |
|---|---|---|---|---|
| Success at 33% hashpower | 0.0308 | 0.1837 | 0.0000 | 0.0006 |
| Success at 50% hashpower | 0.2953 | 0.5693 | 0.1019 | 0.2404 |
| Success at 67% hashpower | 0.7590 | 0.8337 | 0.7574 | 0.7680 |
| Hashpower for 10% success | 40.24% | 28.57% | 49.95% | 45.37% |
| Hashpower for 50% success | 57.18% | 46.68% | 58.58% | 57.03% |

**Table:** Fork-matching success probability, today's rule against the CHIP's rule, each next to the same chain without parking.

<p align="center"><img src="img/fork_attack_plot.png" width="800"></img></p>

**Figure:** Fork matching against parking and finalization: today's rule (10-minute blocks, 10-block finalization) against the CHIP's rule (1-minute blocks, 100-block finalization); dashed lines are the same chains without parking.

The CHIP's curve is never above today's.
It is lower by more than 0.001 from about 14% to 88% hashpower; outside that range the two differ by less than 0.001, and above it both approach 1 (0.988 at 90%: even then the network can find two blocks before his second).
The hashpower needed for 10% success rises from 28.57% to 45.37%, and for 50% success from 46.68% to 57.03%: today a fork has even odds with less than half the hashpower behind it, under the CHIP's rule it takes a clear majority.

Parking raises the attacker's success in this model on both chains, because it lets a lagging fork survive: at 50% hashpower, from 0.2953 to 0.5693 with today's rule and from 0.1019 to 0.2404 with the CHIP's rule.
The CHIP's rule is better than today's and worse than no parking.
Much of the gap between today and the CHIP is already present without parking (0.2953 against 0.1019), where the only difference is the number of blocks in the race.

The aging gate hardly matters here.
With finalization at the depth gate alone the four figures at 50% hashpower are 0.3364, 0.5696, 0.1121 and 0.2404: under either parking rule the difference is in the fourth decimal, because a fork that is still alive when it reaches the depth gate is almost always far enough ahead to stay alive until its first block is two hours old.
Only without parking, where a fork dies the moment it falls behind, does the extra wait cost the attacker something.

Versions of this document up to v1.1.0 used a port of Stone's recursion instead (0.4013 and 0.1843 at 50% hashpower for the two rules, and 53.83% and 57.43% for 50% success).
It differs in two ways. It counts from the tip, so its figures include the chance that the attacker finds no block before the network does. And it advances one honest block at a time and draws the attacker's blocks in that step from a Poisson distribution, as if every honest block took exactly its expected time; that puts his chance of the first block at `1 - exp(-q/p)`, 0.63 at half the hashpower where the race gives 0.50.
The second is its one approximation: counted from the tip and with the count the race implies, his recursion gives the depth-gate figures above times `q`, apart from counting the fork final one block earlier.
`stone_all_attacks.py --fork-model stone` reproduces those numbers, and `verify_stone` checks that port against Stone's published figures (his 0.48 for today's rule at 50% keys the abandonment test on the main chain).

**Why the drip is hard.**
Parking and the aging gate together force the dripping model, for two complementary reasons.

- Parking is primary: a completed secret fork revealed in bulk is a deep reorg and gets parked, so it cannot trigger a switch without roughly double the honest chainwork.
- The aging gate adds a per-node timing wrinkle, because age is measured from each node's local header-received time and therefore differs slightly across the network.
- If the attacker seeds his divergent stub block too early, honest nodes simply switch to it and no split can form; if he seeds it too late, some nodes sit milliseconds short of the aging threshold at reveal and will not finalize until the next block connects.
- Neither wrinkle saves the defender on its own, since a far-behind honest chain is parked and gives the attacker ample time to mine the one extra block that pushes a laggard node over the aging line.
- It is the combination — parking forcing the slow drip and aging forcing per-node timing precision across that drip — that makes the split genuinely hard to execute.

**Detection, response, and the coordination game.**
A fork at or near the 2x lock-in depth is conspicuous: surprise reorgs of that depth (4 blocks before activation, 40 after) do not happen by accident, and a drip reads as a prolonged orphan race that refuses to resolve.
Once detected, the network has until finalization to respond, and the wall-clock timescales are the same by design in both regimes: parking lock-in at ~40 minutes, finalization at ~120 minutes on the aging gate, and an ~80-minute response window.
Faster blocks do not move these milestones; what they change is resolution.
The tenfold-finer block cadence yields ten times more samples of each competing tip per unit time, so a forming split is identified sooner and its hashpower balance is read with far greater statistical certainty — the divergence of the two tips' block-production rates is itself the signal that a partition is underway.

During the ~80-minute window, node operators can:

- identify the attack and alert the ecosystem;
- coordinate manual unparking or finalization of the honest chain;
- refuse to process deposits or withdrawals until resolution.

If major infrastructure coordinates to finalize the honest tip manually, the attacker's chain becomes stranded regardless of its length, and the attacker has spent roughly two hours of hashpower on a chain nobody accepts.
The attack thereby becomes a coordination game in which the attacker bets the ecosystem will fail to respond within ~80 minutes — a poor bet when the attack is publicly visible and only a handful of major node operators need to act.

The fundamental defense remains economic: grow the network's value so that hashpower is scarce and the attack too costly.
Faster blocks leave the total chainwork at stake, the ~33% maintenance floor, the detection milestone, and the response window all unchanged, while making initiation harder for a sub-majority attacker to win and making a split far easier to diagnose in flight.

#### Security Against Targeted Tip Rewrite (Sniping)

A block that collects an unusually high fee, or some other miner extractable value (MEV), invites a competing pool to reorganize it and take the value for itself.
Any pool can try; its chance depends on its share of hashpower and on how many confirmations the block already has.
With 1-minute blocks a sniper who starts while the target has one confirmation has better odds than today, and the prize that makes the attempt worthwhile is a tenth of today's in BCH or less.
Against that, the target collects confirmations ten times faster: a sniper who starts ten minutes after it was mined has lower odds than today unless he holds more than about 56% of the hashpower (see [Sniping: Today Versus the CHIP's Rule](#sniping-today-versus-the-chips-rule)).

Before the high-value transactions are mined, the incentive is only to win the next block, for instance by bringing dormant hashpower online.
Difficulty does not respond, each pool's chance is its relative hashpower, and faster blocks change nothing.

##### The Sniping Race

Notation, used in this section and the next:

- `q`: the attacker's share of total network hashpower.
- `n`: the confirmations the target block has when the attacker starts, his handicap.
- `m`: the blocks the rest of the network has found since the fork, the target block included, so `m = n` at the start; `f`: the blocks the attacker has found.
- `a(m)`: the blocks [parking](./readme.md#block-parking-and-unparking) asks of a chain that reorganizes `m` blocks.
    - Today (10-minute blocks): `a(m) = m + 1` for `m <= 2`, `a(3) = 5`, and `a(m) = 2 * m + 1` from `m = 4`.
    - The CHIP's rule (1-minute blocks): `a(m) = m + 1 + floor(m / 8)` for `m <= 39`, and `a(m) = 2 * m + 1` from `m = 40`.
- `C`: the reward of one block; `X`: the extra value the attacker takes if he wins.

Both lock-ins, where double work starts, are at 2,400 ticks, ~40 minutes.

The attacker forks off below the target block and wins the moment his chain has `a(m)` blocks against the network's `m`.
Each next block is his with probability `q`.
He has lost when the target block is [finalized](#block-finalization): at the first block that arrives two hours or more after the target was received and leaves 10 blocks on top of it today, 100 under the CHIP's rule.

The tables below follow every path of that race to its end, exactly ([sniping.py](./extras/races/sniping.py) prints them; the recursion and its self-tests are in [race.py](./extras/races/race.py), the real clock of the aging gate in [aging.py](./extras/races/aging.py)).
The model assumes constant hashpower shares and equal work per block, and no reaction of the other miners beyond following the parking rule.
How many blocks fit into the two hours depends on where the attacker's hashpower comes from.
The tables assume it comes from outside, so the honest chain keeps its cadence and the attacker adds his own blocks on top: a share of 50% is then as much hashpower again as the network has, 67% twice as much and 75% three times.
The other assumption, hashpower taken away from the honest chain, slows that chain down, and the depth gate then binds before the clock does; `--hash internal` prints those tables, and they differ noticeably only for a majority attacker.
As in the [Bitcoin whitepaper](https://nakamotoinstitute.org/library/bitcoin/#calculations), the odds depend on relative hashpower, not on block time; block time decides how fast `n` grows and how many blocks fit below the lock-in.

##### Sniping Success Probability

**Table:** Probability that a sniper who starts at `n` confirmations and never gives up wins before finalization, today's rule on 10-minute blocks; `a` is the number of blocks he needs if the network finds none in the meantime, `a(n)`.

n | a | q = 0.10 | 0.25 | 0.33 | 0.40 | 0.50 | 0.60 | 0.67 | 0.75 | 0.90
-- | -- | -- | -- | -- | -- | -- | -- | -- | -- | --
1 | 2 | 1.2% | 8.9% | 17% | 26% | 43% | 66% | 84% | 98% | 100%
2 | 3 | 0.10% | 1.8% | 4.4% | 8.5% | 19% | 41% | 66% | 93% | 100%
3 | 5 | 0% | 0.10% | 0.42% | 1.2% | 5.1% | 20% | 45% | 85% | 100%
4 | 9 | 0% | 0% | 0.01% | 0.08% | 1.1% | 8.6% | 28% | 72% | 99.9%
5 | 11 | 0% | 0% | 0% | 0.02% | 0.34% | 4.0% | 17% | 58% | 99.9%
6 | 13 | 0% | 0% | 0% | 0% | 0.10% | 1.7% | 9.0% | 41% | 99.6%
8 | 17 | 0% | 0% | 0% | 0% | 0.01% | 0.18% | 1.6% | 14% | 94%
10 | 21 | 0% | 0% | 0% | 0% | 0% | 0.01% | 0.17% | 2.9% | 68%

**Table:** Probability that a sniper who starts at `n` confirmations and never gives up wins before finalization, the CHIP's rule on 1-minute blocks; `a` is the number of blocks he needs if the network finds none in the meantime, `a(n)`.

n | a | q = 0.10 | 0.25 | 0.33 | 0.40 | 0.50 | 0.60 | 0.67 | 0.75 | 0.90
-- | -- | -- | -- | -- | -- | -- | -- | -- | -- | --
1 | 2 | 1.2% | 11% | 23% | 40% | 76% | 98% | 99.9% | 100% | 100%
2 | 3 | 0.14% | 3.6% | 11% | 25% | 64% | 96% | 99.9% | 100% | 100%
3 | 4 | 0.02% | 1.1% | 4.9% | 15% | 53% | 94% | 99.7% | 100% | 100%
5 | 6 | 0% | 0.09% | 0.86% | 4.8% | 35% | 88% | 99% | 100% | 100%
7 | 8 | 0% | 0.01% | 0.13% | 1.5% | 22% | 79% | 98% | 100% | 100%
8 | 10 | 0% | 0% | 0.06% | 0.85% | 17% | 74% | 97% | 100% | 100%
10 | 12 | 0% | 0% | 0.01% | 0.27% | 9.6% | 62% | 94% | 100% | 100%
20 | 23 | 0% | 0% | 0% | 0% | 0.16% | 8.2% | 43% | 99.7% | 100%
30 | 34 | 0% | 0% | 0% | 0% | 0% | 0.03% | 2.0% | 92% | 100%
39 | 44 | 0% | 0% | 0% | 0% | 0% | 0% | 0.07% | 63% | 100%
40 | 81 | 0% | 0% | 0% | 0% | 0% | 0% | 0.05% | 58% | 100%
50 | 101 | 0% | 0% | 0% | 0% | 0% | 0% | 0% | 14% | 100%
60 | 121 | 0% | 0% | 0% | 0% | 0% | 0% | 0% | 0.78% | 100%
80 | 161 | 0% | 0% | 0% | 0% | 0% | 0% | 0% | 0% | 98%
100 | 201 | 0% | 0% | 0% | 0% | 0% | 0% | 0% | 0% | 27%

A minority sniper's chance falls steeply with every confirmation the target already has: with 40% of the hashpower, 26%, 8.5% and 1.2% at 1, 2 and 3 confirmations today, and 40%, 25% and 15% at the first three one-minute confirmations, down to 0.27% at the tenth.

The lock-in bounds the race wherever the sniper starts.
In practice he has to finish before the target is 40 minutes deep, because from then on he must out-work the network two to one.
Today that leaves three blocks, so even a sniper with 60% of the hashpower has 66% at one confirmation and 20% at three.
Under the CHIP's rule it leaves 39 blocks at 12.5% of extra work, so the same sniper is near certain at the first confirmations (98% at one, 94% at three) and falls as the lock-in nears: 62% at 10 confirmations and 8.2% at 20.
For the same reason there is no step in the table between `n = 39` and `n = 40`: a sniper who starts that late is still racing when the lock-in passes.
Past the lock-in a sniper needs well over two thirds of the hashpower: at 75% he has 72% at 4 confirmations today, and 58% at 40 confirmations under the CHIP's rule, falling to 14% at 50.
The two-hour clock matters only to a majority sniper: at normal cadence the target has 10 or 100 blocks on top of it before it is two hours old, so the race runs some blocks past the depth gate, and only a majority sniper has a use for them (with the depth gate alone, 55% and 28% in the two cases just given).

##### Sniping Break-Even

A feasible attempt must also be worth the risk.
Measured against mining honestly with the same hashpower, the sniper loses the reward `C` of every block on a chain he abandons, and gains `X` if he wins (his blocks then earn their rewards as they would have on the honest chain).
At every point of the race he continues or stops, whichever is worth more to him.
The break-even ratio `X / C` is the smallest prize, in block rewards, for which starting the attempt has a positive expected value; below it no strategy pays.

**Table:** Break-even ratio `X / C` for a sniper who starts at `n` confirmations, today's rule on 10-minute blocks (* indicates a ratio above 10,000).

n | q = 0.10 | 0.25 | 0.33 | 0.40 | 0.50 | 0.60 | 0.67 | 0.75 | 0.90
-- | -- | -- | -- | -- | -- | -- | -- | -- | --
1 | 8.9 | 2.8 | 1.8 | 1.3 | 0.80 | 0.47 | 0.30 | 0.13 | 0.00
2 | 108 | 18 | 10 | 6.6 | 3.8 | 2.2 | 1.4 | 0.65 | 0.00
3 | * | 336 | 120 | 59 | 26 | 12 | 6.5 | 2.1 | 0.00
4 | * | * | 6,610 | 1,338 | 214 | 49 | 19 | 4.9 | 0.00
5 | * | * | * | 6,578 | 639 | 105 | 35 | 8.9 | 0.01
6 | * | * | * | * | 2,017 | 236 | 67 | 16 | 0.05
8 | * | * | * | * | * | 1,731 | 321 | 57 | 0.72
10 | * | * | * | * | * | * | 2,501 | 245 | 3.9

**Table:** Break-even ratio `X / C` for a sniper who starts at `n` confirmations, the CHIP's rule on 1-minute blocks (* indicates a ratio above 10,000).

n | q = 0.10 | 0.25 | 0.33 | 0.40 | 0.50 | 0.60 | 0.67 | 0.75 | 0.90
-- | -- | -- | -- | -- | -- | -- | -- | -- | --
1 | 8.9 | 2.8 | 1.7 | 1.2 | 0.64 | 0.18 | 0.01 | 0.00 | 0.00
2 | 99 | 14 | 7.4 | 4.4 | 2.0 | 0.49 | 0.03 | 0.00 | 0.00
3 | 918 | 54 | 22 | 11 | 4.5 | 0.96 | 0.06 | 0.00 | 0.00
5 | * | 628 | 147 | 53 | 15 | 2.5 | 0.21 | 0.00 | 0.00
7 | * | * | 1,063 | 214 | 34 | 4.9 | 0.56 | 0.00 | 0.00
8 | * | * | 2,685 | 393 | 48 | 6.7 | 0.84 | 0.00 | 0.00
10 | * | * | * | 1,229 | 93 | 12 | 1.8 | 0.00 | 0.00
20 | * | * | * | * | 3,533 | 149 | 30 | 0.71 | 0.00
30 | * | * | * | * | * | * | 1,058 | 16 | 0.00
39 | * | * | * | * | * | * | * | 85 | 0.00
40 | * | * | * | * | * | * | * | 101 | 0.00
50 | * | * | * | * | * | * | * | 602 | 0.00
60 | * | * | * | * | * | * | * | 7,621 | 0.00
80 | * | * | * | * | * | * | * | * | 3.5
100 | * | * | * | * | * | * | * | * | 393

At one confirmation the ratios are low because the attempt is cheap to abandon: a sniper who has found no block when the network extends the target has lost nothing.
With 40% of the hashpower he breaks even at 1.3 block rewards today, and wins about 20% of the time with the strategy that breaks even, against 26% if he never gives up.

The ratio grows steeply with the handicap, so the only cheap attempt is the immediate one: at 40% of the hashpower, 6.6, 59 and 1,338 block rewards at 2, 3 and 4 confirmations today, and 4.4, 11 and 53 at 2, 3 and 5 one-minute confirmations, reaching 1,229 at the tenth.

##### Sniping: Today Versus the CHIP's Rule

**Table:** Sniping success probability, today's rule against the CHIP's rule. "a vs b" is a start at `a` confirmations on 10-minute blocks against `b` on 1-minute blocks.

Start | Today at 33% | CHIP at 33% | Today at 50% | CHIP at 50% | Today at 67% | CHIP at 67% | Curves cross at | Success at the crossing
-- | -- | -- | -- | -- | -- | -- | -- | --
1 vs 1 | 0.1663 | 0.2320 | 0.4307 | 0.7596 | 0.8401 | 0.9994 | never | 
2 vs 11 | 0.0443 | 0.0000 | 0.1934 | 0.0706 | 0.6631 | 0.9172 | 56.15% | 0.3105
3 vs 21 | 0.0042 | 0.0000 | 0.0506 | 0.0009 | 0.4486 | 0.3560 | 68.92% | 0.5436
4 vs 31 | 0.0001 | 0.0000 | 0.0107 | 0.0000 | 0.2810 | 0.0131 | 72.99% | 0.6019
5 vs 41 | 0.0000 | 0.0000 | 0.0034 | 0.0000 | 0.1688 | 0.0003 | 75.30% | 0.5948

**Table:** Prize worth sniping for, in BCH (break-even ratio times the block reward, 3.125 BCH today and 0.3125 BCH on 1-minute blocks; * indicates more than a million BCH).

Start | Today at 10% | CHIP at 10% | Today at 25% | CHIP at 25% | Today at 40% | CHIP at 40% | Today at 50% | CHIP at 50%
-- | -- | -- | -- | -- | -- | -- | -- | --
1 vs 1 | 27.9 | 2.8 | 8.9 | 0.87 | 4.1 | 0.37 | 2.5 | 0.20
2 vs 11 | 337 | * | 56.0 | 554,518 | 20.5 | 689 | 11.8 | 39.8
3 vs 21 | 34,706 | * | 1,050 | * | 185 | 424,847 | 79.7 | 1,792
4 vs 31 | * | * | 203,573 | * | 4,181 | * | 668 | *
5 vs 41 | * | * | * | * | 20,557 | * | 1,995 | *

- **At the same confirmation count the CHIP's rule gives the sniper more.**
Starting at one confirmation he has 0.76 against 0.43 with half the hashpower, and the curves never cross.
Below the lock-in the CHIP's rule asks for 12.5% of extra work where today's asks for a two-block lead at depth 3 and double work from depth 4, and the sniper has 39 blocks instead of 3 before the lock-in.
- **At the same wall-clock delay it gives him less, short of a majority.**
A target with `n` confirmations has `n - 1` blocks on top of it, so ten minutes after it was mined it has on average two confirmations today and eleven on 1-minute blocks: 0.07 against 0.19 at half the hashpower, and less than 0.0001 against 0.04 at a third.
The curves cross at 56.15% for a ten-minute delay, and at 68.92%, 72.99% and 75.30% for 20, 30 and 40 minutes.
- **The prize worth sniping for is at least ten times lower in BCH at the same confirmation count, and higher at the same delay.**
At one confirmation a pool with 40% of the hashpower breaks even at about 4.1 BCH today and about 0.37 BCH on 1-minute blocks (a pool with 10% at about 28 BCH and 2.8 BCH).
A factor of ten comes from the block reward, the rest from the rule.
Ten minutes after the target was mined the same pool needs about 689 BCH where today it needs about 21.

The cheap attempt therefore moves earlier, and for its first few minutes it is cheaper and likelier to succeed than today.
Measured against a sniper who starts at once today, a sniper on 1-minute blocks has odds at least as good only at the first confirmation with 40% of the hashpower, up to the 4th with half and up to the 9th with 60%; the prize he needs is no larger in BCH up to the 3rd confirmation with 40% or half of the hashpower and up to the 6th with 60%.
A pool that needs longer than that to notice the block and redirect its hashpower is worse off than it would be today.

How often a block carries that much is an empirical matter, and it is censused in [extras/fees](./extras/fees/readme.md).
Over the 497,768 blocks from the fork to height 976,326, 404 carried at least 0.37 BCH of fees (43 a year), 129 at least 0.87 BCH (14 a year), 12 at least 2.5 BCH (1.3 a year), and 4 at least 4.1 BCH; one ever reached 8.9 BCH and none reached 27.9 BCH.
Those are the break-even prizes of the tables above: about 0.370 BCH is what pays a pool with 40% of the hashpower under the CHIP's rule and 0.865 BCH under 25%, while 2.5, 4.08 and 8.88 BCH pay 50%, 40% and 25% of it today.
The tail is not merely thin but has gone quiet: the last block carrying 0.37 BCH of fees is 92,261 blocks back (about 1.8 years), the last carrying 2.5 BCH is 108,299 back (2.1 years), and the last carrying 4.1 BCH is 243,515 back (4.6 years).
A block's total fees bound the prize a fee-driven attempt can collect, since re-mining its transactions recovers at most those fees; the census is therefore an upper bound on how often fee sniping is worth attempting, and it does not cover prizes that are not fees, such as an anyone-can-spend output.

**Implications for Bitcoin Cash**

Because BCH is a minority buyer of SHA256d hashes, there is a possibility, however unlikely, of some pool temporarily redirecting its hashpower allocated to BTC towards BCH in order to out-work a parked tip two to one (the 2x attack) and quickly "steal" a tempting transaction.
In the case of BTC, the 2x attack is infeasible because there is nowhere to acquire this power from.
Even so, success probability decays exponentially with increasing `n`, and the struggle would resolve when `n` grows enough to reduce potential payoff below profitability.
Attempts to strong-arm a high fee transaction beyond a few confirmations would result in a costly hash war for everyone involved with uncertain outcomes, which should serve as enough of a deterrent.

There is relevant precedent: allowing "SegWit recovery" transactions on BCH [led to a struggle over thousands of BCH](https://www.coinbase.com/en-gb/blog/a-deep-dive-into-the-recent-bch-hard-fork-incident) that became free for any miner's taking, resulting in a 2-block reorg.
This was likely a one-off occurrence, and we do not expect such extreme events to repeat, even with faster blocks.

#### Security Against Double-Spend Attack

A double-spender pays a recipient `X`, mines a secret chain that omits the payment, waits until the recipient has seen enough confirmations to release the goods, then publishes his chain to reverse the payment.
Anyone who controls hashpower and can commit the capital can try.
In the model used below, a recipient who scales the wait to the same expected waiting time (ten 1-minute confirmations for each 10-minute one) is safer than today against attackers below a crossing hashpower and less safe above it: about 49% of the hashpower for waits short of the lock-in and about two thirds from the lock-in on (see [Double Spend: Today Versus the CHIP's Rule](#double-spend-today-versus-the-chips-rule)).

##### The Double-Spend Race

Notation and model are those of [the previous section](#the-sniping-race), with two differences.
The attacker starts with the payment still in the mempool, so there is no handicap: the race begins at `m = 0`, and `m` is also the payment's confirmation count.
And he cannot win before the recipient, who waits for `z` confirmations, has released the goods: he wins if, at any moment from `m = z` on, his chain has `a(m)` blocks.
The race ends when the payment's block is finalized, and the two-hour clock starts when that block is received.
The age of the attacker's own blocks plays no part: honest nodes switch to his chain on work and the parking rule alone, so he can mine all of it in secret.
(It does matter in an attack that aims at conflicting finalization, where the fork's first block must be public and two hours old on the nodes meant to finalize it; see [Security Against Parking Chain Split](#security-against-parking-chain-split).)

It differs from sniping in four ways:

1. It is not opportunistic.
It needs a deliberate set-up and committed capital, the value sent to the target.
2. The attacker cannot win early.
Meeting the requirement before the honest chain reaches `z` blocks gains him nothing: he must keep mining, with more chainwork at risk, and the requirement that counts is the one at the release depth or later.
3. He can only bail out early: revealing a leading chain recovers the coinbase revenue but not the prize, because the recipient never releases the goods.
4. The honest chain keeps growing during the secret mining, raising the chainwork to beat and, from the lock-in on, doubling it.

The [Bitcoin whitepaper](https://nakamotoinstitute.org/library/bitcoin/#calculations) analysis is this race with no parking, no finalization and an attacker who never gives up, however far behind.
It shows that a minority attacker cannot expect to double-spend a recipient who waits for enough confirmations, and that, given enough time, a 51% attacker double-spends any transaction with certainty.
Real attackers are bounded, and on Bitcoin Cash parking places obstacles at its thresholds and finalization a hard boundary.

The tables are printed by [double_spend.py](./extras/races/double_spend.py), on the same recursion and under the same assumption: the attacker's hashpower comes from outside.
The aging gate changes nothing below half the hashpower, where the attacker has lost long before the clock matters, and lengthens the race for a majority attacker: against a wait of 10 confirmations today an attacker with 67% has 0.66, where the depth gate alone would leave him 0.55; against 100 one-minute confirmations 0.68 instead of 0.56.
With his hashpower taken from the honest chain the figures are those of the depth gate alone to within 0.0002 (`--hash internal`; `--no-aging` gives the depth gate alone).
The simplest win is at the moment of release, when the attacker has `a(z)` blocks before the network finds block `z + 1`.
The race adds the paths on which he gets there later: at `z = 1` and `q = 0.33` it gives 31% against 25%; the same race with no parking and no finalization gives 38%.

##### Double-Spend Success Probability

**Table:** Probability to double-spend a recipient who waits for `z` confirmations, today's rule on 10-minute blocks; `a` is the number of blocks the attacker needs at the release depth, `a(z)`.

z | a | q = 0.10 | 0.25 | 0.33 | 0.40 | 0.50 | 0.60 | 0.67 | 0.75 | 0.90
-- | -- | -- | -- | -- | -- | -- | -- | -- | -- | --
1 | 2 | 3.0% | 19% | 31% | 44% | 63% | 82% | 93% | 99% | 100%
2 | 3 | 0.86% | 11% | 22% | 34% | 55% | 78% | 91% | 99% | 100%
3 | 5 | 0.04% | 2.7% | 8.6% | 18% | 39% | 68% | 87% | 99% | 100%
4 | 9 | 0% | 0.11% | 0.95% | 4.0% | 18% | 51% | 79% | 98% | 100%
5 | 11 | 0% | 0.03% | 0.43% | 2.4% | 14% | 46% | 77% | 98% | 100%
6 | 13 | 0% | 0.01% | 0.20% | 1.4% | 11% | 42% | 75% | 97% | 100%
8 | 17 | 0% | 0% | 0.04% | 0.52% | 6.8% | 36% | 70% | 97% | 100%
10 | 21 | 0% | 0% | 0.01% | 0.17% | 3.8% | 29% | 66% | 96% | 100%
11 | 23 | 0% | 0% | 0% | 0.01% | 0.52% | 11% | 41% | 72% | 76%
13 | 27 | 0% | 0% | 0% | 0% | 0.06% | 3.3% | 20% | 49% | 54%
15 | 31 | 0% | 0% | 0% | 0% | 0% | 0.60% | 6.8% | 27% | 32%
18 | 37 | 0% | 0% | 0% | 0% | 0% | 0.02% | 0.62% | 6.5% | 10%
20 | 41 | 0% | 0% | 0% | 0% | 0% | 0% | 0.08% | 1.7% | 3.7%

**Table:** Probability to double-spend a recipient who waits for `z` confirmations, the CHIP's rule on 1-minute blocks; `a` is the number of blocks the attacker needs at the release depth, `a(z)`.

z | a | q = 0.10 | 0.25 | 0.33 | 0.40 | 0.50 | 0.60 | 0.67 | 0.75 | 0.90
-- | -- | -- | -- | -- | -- | -- | -- | -- | -- | --
1 | 2 | 3.1% | 21% | 37% | 56% | 85% | 99% | 99.9% | 100% | 100%
2 | 3 | 0.95% | 14% | 30% | 49% | 82% | 99% | 99.9% | 100% | 100%
3 | 4 | 0.30% | 9.2% | 24% | 44% | 80% | 99% | 99.9% | 100% | 100%
5 | 6 | 0.03% | 4.3% | 16% | 36% | 77% | 98% | 99.9% | 100% | 100%
7 | 8 | 0% | 1.9% | 10% | 29% | 73% | 98% | 99.9% | 100% | 100%
8 | 10 | 0% | 0.75% | 6.3% | 23% | 69% | 98% | 99.9% | 100% | 100%
10 | 12 | 0% | 0.39% | 4.5% | 19% | 67% | 98% | 99.9% | 100% | 100%
20 | 23 | 0% | 0.01% | 0.63% | 7.7% | 55% | 96% | 99.9% | 100% | 100%
30 | 34 | 0% | 0% | 0.09% | 3.1% | 45% | 95% | 99.9% | 100% | 100%
39 | 44 | 0% | 0% | 0.01% | 1.1% | 33% | 92% | 99.7% | 100% | 100%
40 | 81 | 0% | 0% | 0% | 0% | 0.02% | 12% | 82% | 100% | 100%
50 | 101 | 0% | 0% | 0% | 0% | 0% | 8.1% | 80% | 100% | 100%
60 | 121 | 0% | 0% | 0% | 0% | 0% | 5.7% | 78% | 100% | 100%
80 | 161 | 0% | 0% | 0% | 0% | 0% | 2.7% | 73% | 100% | 100%
100 | 201 | 0% | 0% | 0% | 0% | 0% | 1.1% | 68% | 100% | 100%
101 | 203 | 0% | 0% | 0% | 0% | 0% | 0.46% | 65% | 97% | 97%
121 | 243 | 0% | 0% | 0% | 0% | 0% | 0% | 17% | 51% | 51%
131 | 263 | 0% | 0% | 0% | 0% | 0% | 0% | 1.7% | 19% | 19%
141 | 283 | 0% | 0% | 0% | 0% | 0% | 0% | 0.03% | 4.0% | 4.0%
148 | 297 | 0% | 0% | 0% | 0% | 0% | 0% | 0% | 0.93% | 0.93%

Under today's rule the requirement goes from a two-block lead to double work between the 3rd and the 4th confirmation, and an attacker with half the hashpower falls from 39% to 18%.
Under the CHIP's rule the step is between the 39th and the 40th confirmation, and it is sharper: from 33% to 0.02% at half the hashpower and from 92% to 12% at 60%.
Short of the lock-in the 12.5% of extra work does not stop an attacker with half the hashpower or more, who has until the 39th block to get one block in eight ahead.
From the lock-in on, under the CHIP's rule, an attacker needs close to two thirds of the hashpower, enough to out-work the network two to one, for more than a small chance (12% at 60%); under today's rule the coarser blocks still leave 51% at 60% and 18% at half the hashpower at 4 confirmations.

The last rows of both tables are waits longer than the depth gate.
A block with 10 or 100 blocks on top is final only once it is also two hours old, so a recipient who releases at 11 or 101 confirmations is usually releasing before finality, and an attacker with enough hashpower still has a race to win: 41% for an attacker with 67% of the hashpower at 11 confirmations and 65% at 101.
His chance then falls with every further confirmation, as the block becomes final on more and more paths.
Once the block is final the odds are 0% whatever the hashpower.
[Waiting by Confirmation Count](#waiting-by-confirmation-count) turns this into guidance.

##### Double-Spend Break-Even

The accounting is that of [Sniping Break-Even](#sniping-break-even), with one addition: an attacker who publishes a chain that meets the parking requirement before the release loses nothing (he keeps the block rewards) and gains nothing.
The break-even ratio `X / C` is the smallest payment, in block rewards, for which starting the attack has a positive expected value.

**Table:** Break-even ratio `X / C` for a double spend against `z` confirmations, today's rule on 10-minute blocks (* indicates a ratio above 10,000).

z | q = 0.10 | 0.25 | 0.33 | 0.40 | 0.50 | 0.60 | 0.67 | 0.75 | 0.90
-- | -- | -- | -- | -- | -- | -- | -- | -- | --
1 | 4.3 | 1.3 | 0.81 | 0.56 | 0.31 | 0.16 | 0.09 | 0.03 | 0.00
2 | 22 | 4.0 | 2.2 | 1.4 | 0.73 | 0.34 | 0.16 | 0.05 | 0.00
3 | 508 | 26 | 11 | 5.0 | 1.8 | 0.60 | 0.24 | 0.06 | 0.00
4 | * | 624 | 99 | 28 | 6.0 | 1.3 | 0.41 | 0.08 | 0.00
5 | * | 2,196 | 227 | 51 | 9.6 | 1.7 | 0.48 | 0.09 | 0.00
6 | * | 7,563 | 509 | 92 | 14 | 2.1 | 0.54 | 0.09 | 0.00
8 | * | * | 2,431 | 273 | 28 | 3.0 | 0.65 | 0.10 | 0.00
10 | * | * | * | 801 | 51 | 4.0 | 0.73 | 0.10 | 0.00
11 | * | * | * | 9,819 | 212 | 11 | 1.5 | 0.16 | 0.00
13 | * | * | * | * | 1,197 | 33 | 3.3 | 0.26 | 0.00
15 | * | * | * | * | * | 134 | 10 | 0.55 | 0.00
18 | * | * | * | * | * | 2,056 | 84 | 2.8 | 0.00
20 | * | * | * | * | * | * | 471 | 11 | 0.00

**Table:** Break-even ratio `X / C` for a double spend against `z` confirmations, the CHIP's rule on 1-minute blocks (* indicates a ratio above 10,000).

z | q = 0.10 | 0.25 | 0.33 | 0.40 | 0.50 | 0.60 | 0.67 | 0.75 | 0.90
-- | -- | -- | -- | -- | -- | -- | -- | -- | --
1 | 4.3 | 1.3 | 0.81 | 0.52 | 0.26 | 0.07 | 0.00 | 0.00 | 0.00
2 | 22 | 3.8 | 2.0 | 1.2 | 0.53 | 0.12 | 0.00 | 0.00 | 0.00
3 | 83 | 8.1 | 3.8 | 2.1 | 0.83 | 0.16 | 0.01 | 0.00 | 0.00
5 | 883 | 25 | 9.4 | 4.5 | 1.4 | 0.22 | 0.01 | 0.00 | 0.00
7 | 8,769 | 69 | 20 | 7.9 | 1.9 | 0.27 | 0.01 | 0.00 | 0.00
8 | * | 196 | 39 | 12 | 2.3 | 0.29 | 0.01 | 0.00 | 0.00
10 | * | 406 | 60 | 16 | 2.7 | 0.31 | 0.01 | 0.00 | 0.00
20 | * | * | 522 | 60 | 4.6 | 0.37 | 0.01 | 0.00 | 0.00
30 | * | * | 3,588 | 167 | 6.5 | 0.39 | 0.01 | 0.00 | 0.00
39 | * | * | * | 442 | 8.2 | 0.40 | 0.01 | 0.00 | 0.00
40 | * | * | * | * | 3,548 | 3.7 | 0.02 | 0.00 | 0.00
50 | * | * | * | * | * | 8.8 | 0.02 | 0.00 | 0.00
60 | * | * | * | * | * | 16 | 0.02 | 0.00 | 0.00
80 | * | * | * | * | * | 43 | 0.03 | 0.00 | 0.00
100 | * | * | * | * | * | 102 | 0.03 | 0.00 | 0.00
101 | * | * | * | * | * | 298 | 0.03 | 0.00 | 0.00
121 | * | * | * | * | * | * | 0.22 | 0.00 | 0.00
131 | * | * | * | * | * | * | 3.2 | 0.00 | 0.00
141 | * | * | * | * | * | * | 216 | 0.00 | 0.00
148 | * | * | * | * | * | * | 8,511 | 0.00 | 0.00

The ratios are low at short waits because an attempt is cheap to abandon: the attacker risks a block or two and stops when he falls behind.
They say whether an attempt pays on average, not how often it succeeds: at `z = 1` an attacker with 10% of the hashpower breaks even at 4.3 block rewards, and succeeds about 2% of the time with the strategy that breaks even and about 3% if he never gives up.

A minority attacker's ratio grows steeply with `z`, so a double spend against higher confirmations is implausible for him.
An attacker with two thirds of the hashpower or more has a ratio below 1 at every wait up to the depth gate: he is likely enough to win that almost any payment is worth reversing, and no number of confirmations short of that gate prices him out.

**Table:** Largest payment a wait covers, in BCH (break-even ratio times the block reward, 3.125 BCH today and 0.3125 BCH on 1-minute blocks; * indicates more than a million BCH).

Wait | Today at 33% | CHIP at 33% | Today at 40% | CHIP at 40% | Today at 50% | CHIP at 50% | Today at 60% | CHIP at 60%
-- | -- | -- | -- | -- | -- | -- | -- | --
1 vs 1 | 2.5 | 0.25 | 1.7 | 0.16 | 0.96 | 0.08 | 0.49 | 0.02
1 vs 10 | 2.5 | 18.8 | 1.7 | 4.9 | 0.96 | 0.84 | 0.49 | 0.10
2 vs 20 | 7.0 | 163 | 4.4 | 18.8 | 2.3 | 1.4 | 1.1 | 0.12
3 vs 30 | 34.0 | 1,121 | 15.5 | 52.3 | 5.7 | 2.0 | 1.9 | 0.12
4 vs 40 | 309 | * | 86.2 | * | 18.7 | 1,109 | 4.0 | 1.2
5 vs 50 | 710 | * | 160 | * | 30.0 | 7,382 | 5.3 | 2.8
6 vs 60 | 1,589 | * | 287 | * | 45.0 | 45,408 | 6.6 | 4.9
10 vs 100 | 37,809 | * | 2,503 | * | 159 | * | 12.4 | 32.0

With one tenth of the block reward, the same payment is ten times as many block rewards on 1-minute blocks.
Against an attacker with half the hashpower, 1 confirmation today and the 10 one-minute confirmations of the same expected waiting time cover about the same payment (about 1.0 BCH and 0.8 BCH); against a minority attacker the ten cover more (4.9 BCH against 1.7 BCH at 40%), and against 60% less.
At the lock-in the amounts jump: against half the hashpower, 4 confirmations today cover about 19 BCH and 40 one-minute confirmations about 1,100 BCH.

The `X` in these thresholds is the attacker's aggregate across all simultaneous targets, not the amount visible to any single recipient.
Attacking several victims in parallel requires a distinct deposit to each, so the attacker's capital requirement grows with the number of targets.
What parallelization buys him is that each deposit stays small relative to the whole, so every exchange picks its confirmation requirement from an amount far below the combined payoff, which one secret chain then realizes by reversing all the deposits together.
An individual exchange sees only its own deposit, so this blind spot can systematically lower the bar each recipient applies.
The number of venues is finite, which bounds the aggregate, but no single recipient can close the blind spot alone.

##### Double Spend: Today Versus the CHIP's Rule

**Table:** Double-spend success probability, today's rule against the CHIP's rule. "a vs b" is a wait of `a` confirmations on 10-minute blocks against `b` on 1-minute blocks.

Wait | Today at 33% | CHIP at 33% | Today at 50% | CHIP at 50% | Today at 67% | CHIP at 67% | Curves cross at | Success at the crossing
-- | -- | -- | -- | -- | -- | -- | -- | --
1 vs 1 | 0.3119 | 0.3712 | 0.6324 | 0.8488 | 0.9306 | 0.9997 | never | 
1 vs 10 | 0.3119 | 0.0452 | 0.6324 | 0.6730 | 0.9306 | 0.9994 | 48.76% | 0.6082
2 vs 20 | 0.2173 | 0.0063 | 0.5540 | 0.5543 | 0.9130 | 0.9991 | 49.99% | 0.5537
3 vs 30 | 0.0857 | 0.0009 | 0.3903 | 0.4489 | 0.8692 | 0.9986 | 48.60% | 0.3553
4 vs 40 | 0.0095 | 0.0000 | 0.1804 | 0.0002 | 0.7894 | 0.8238 | 66.45% | 0.7688
5 vs 50 | 0.0043 | 0.0000 | 0.1411 | 0.0000 | 0.7675 | 0.8006 | 66.52% | 0.7481
6 vs 60 | 0.0020 | 0.0000 | 0.1107 | 0.0000 | 0.7465 | 0.7779 | 66.58% | 0.7283
10 vs 100 | 0.0001 | 0.0000 | 0.0379 | 0.0000 | 0.6593 | 0.6780 | 66.81% | 0.6488

At confirmation counts with the same expected waiting time (ten 1-minute confirmations for each 10-minute one) the CHIP's rule gives the attacker a lower success probability than today's rule below a crossing hashpower and a higher one above it.
For waits short of the lock-in the crossing is near half the hashpower: 48.76% for 1 vs 10 confirmations, 49.99% for 2 vs 20 and 48.60% for 3 vs 30.
From the lock-in on, where both rules ask for double work, it is near two thirds: 66.45% for 4 vs 40, rising to 66.81% for 10 vs 100.
Above each crossing the CHIP's rule stays worse until both curves reach 1, at about 78% to 80% of the hashpower.
At the same confirmation count, examined for 1 vs 1 only, the CHIP's rule is worse than today's wherever the curves differ, by more than 0.001 from about 12% to about 78% of the hashpower (0.85 against 0.63 at 50%).

For a recipient: scaling the wait to the same expected waiting time is safer than today, or equal to within 0.001, against any attacker with less than 48.5% of the hashpower, at every wait examined.
Against an attacker with half the hashpower it is somewhat less safe than today at 10 and 30 minutes (0.67 against 0.63 at 1 vs 10, 0.45 against 0.39 at 3 vs 30), equal at 20 minutes, and far safer from 40 minutes on (0.0002 against 0.18 at 4 vs 40).
Against 67% it is less safe at every wait examined: the attacker is near certain to succeed short of the lock-in, where today gives him 0.87 to 0.93, and has 0.82 against 0.79 at 4 vs 40.
Matching today's 1, 2 and 3 confirmations takes 14, 21 and 35 one-minute confirmations against half the hashpower, and 2, 4 and 8 against a third.
Waiting for 1 confirmation on 1-minute blocks is less safe than waiting for 1 on 10-minute blocks.

These are results of a model, not properties of the rule.
Versions of this document up to v1.1.0 used a port of Stone's limited double spend instead, which counted the attacker as successful before the recipient had released anything; `stone_all_attacks.py --ds-model stone` reproduces those numbers, and the docstring of `limitedDoubleSpendAttack_iter()` in that file lists the differences.

Two things likely produce the crossing.
Ten times as many blocks in the same time hurt a minority attacker and help one near or above half the hashpower: the no-parking curves cross at almost the same point (47.51% for 1 vs 10).
And short of the lock-in the CHIP's rule asks an overtaking chain for 12.5% more work, where today's rule asks for a two-block lead at depth 3 and double work from depth 4.
From the lock-in on both rules ask for double work, which an attacker supplies in expectation with two thirds of the hashpower, and the curves cross there.
The low requirement short of the lock-in has the opposite effect in the fork-matching model of [Security Against Parking Chain Split](#security-against-parking-chain-split), where the CHIP's rule never gives the attacker a higher success probability than today's.

That the CHIP's rule is still somewhat worse just above two thirds (0.80 against 0.77 at 5 vs 50 and 67%) is an effect of the finer block interval, not of the parking rule.
Double work is a threshold at `q = 2/3`, and the more blocks a race has, the less luck decides it and the steeper the curve around the threshold.

**Table:** Double-spend success against a 50-minute wait at three block intervals: today's rule on 10-minute blocks, the CHIP's rule on 1-minute blocks, and the same rule in ticks on a hypothetical 6-second block. All three with the depth gate alone, so that only the block interval differs.

Block interval | q = 0.60 | q = 0.64 | q = 0.70 | q = 0.75
-- | -- | -- | -- | --
10 minutes | 0.45 | 0.60 | 0.82 | 0.93
1 minute | 0.08 | 0.41 | 0.96 | 1.00
6 seconds | 0.00 | 0.03 | 1.00 | 1.00

In the limit the curve is a step from 0 to 1 at two thirds.
Finer blocks take chance away from both sides: an attacker below the threshold loses, and one above it wins, with more certainty.

<p align="center"><img src="img/double_spend_plot_1_1.png" width="800"></img></p>

**Figure:** Double-spend success with a wait of 1 confirmation on both chains (1 × 10 minutes vs 1 × 1 minute). The CHIP curve is above today's wherever the two differ, by more than 0.001 from about 12% to about 78% of the hashpower (CHIP 0.85, today 0.63 at 50%).

<p align="center"><img src="img/double_spend_plot_1_10.png" width="800"></img></p>

**Figure:** A 1-confirmation wait scaled to the same expected waiting time (1 × 10 minutes vs 10 × 1 minute). The CHIP curve is below today's up to 48.76% of the hashpower, where both give 0.61, and above it beyond (at 33%: CHIP 0.05, today 0.31; at 50%: CHIP 0.67, today 0.63).

<p align="center"><img src="img/double_spend_plot_10_100.png" width="800"></img></p>

**Figure:** A 10-confirmation wait scaled to the same expected waiting time (10 × 10 minutes vs 100 × 1 minute). The CHIP curve is below today's up to 66.81% of the hashpower, where both give 0.65, and above it beyond (CHIP 0.68, today 0.66 at 67%; CHIP 0.96, today 0.81 at 70%), the steeper curve of the finer block interval.
In all three figures parking lowers the attacker's success on both chains, the opposite of its effect in the fork-matching figure.
The figures are drawn by `double_spend.py --plots`; the grey "unbounded" curves are the same race with no parking and no finalization, an upper bound on the others.

##### Waiting by Confirmation Count

A service can ask its node whether a block is final, or it can count confirmations, which is simpler to build and the same on every chain.
Counting is probabilistic: at normal cadence a block is final when the block that brings it to `z` confirmations arrives more than two hours after it was received, which is the case when fewer than `z - 1` blocks were found in those two hours.
The tables give that chance, and what is left to an attacker against a recipient who releases at `z` confirmations whether or not the block is final by then.

**Table:** Waiting by confirmation count, today's rule on 10-minute blocks: the chance that the payment's block is final at `z` confirmations on a chain at normal cadence, and what is left to an attacker against a recipient who releases then (success probability, and break-even `X / C` in brackets; * above 10,000). `Minutes` is `z` block intervals.

z | Minutes | Final at z | q = 0.50 | q = 0.60 | q = 0.67 | q = 0.75
-- | -- | -- | -- | -- | -- | --
6 | 60 | 0% | 11% (14) | 42% (2.1) | 75% (0.54) | 97% (0.09)
10 | 100 | 0% | 3.8% (51) | 29% (4.0) | 66% (0.73) | 96% (0.10)
11 | 110 | 24% | 0.52% (212) | 11% (11) | 41% (1.5) | 72% (0.16)
12 | 120 | 35% | 0.19% (474) | 6.6% (18) | 30% (2.1) | 61% (0.19)
13 | 130 | 46% | 0.06% (1,197) | 3.3% (33) | 20% (3.3) | 49% (0.26)
14 | 140 | 58% | 0.02% (3,428) | 1.5% (64) | 12% (5.5) | 38% (0.36)
15 | 150 | 68% | 0% (*) | 0.60% (134) | 6.8% (10) | 27% (0.55)
16 | 160 | 77% | 0% (*) | 0.22% (303) | 3.4% (19) | 18% (0.88)
18 | 180 | 90% | 0% (*) | 0.02% (2,056) | 0.62% (84) | 6.5% (2.8)
20 | 200 | 96% | 0% (*) | 0% (*) | 0.08% (471) | 1.7% (11)
23 | 230 | 99% | 0% (*) | 0% (*) | 0% (*) | 0.13% (120)
26 | 260 | 99.9% | 0% (*) | 0% (*) | 0% (*) | 0.01% (2,064)

**Table:** Waiting by confirmation count, the CHIP's rule on 1-minute blocks: the chance that the payment's block is final at `z` confirmations on a chain at normal cadence, and what is left to an attacker against a recipient who releases then (success probability, and break-even `X / C` in brackets; * above 10,000). `Minutes` is `z` block intervals.

z | Minutes | Final at z | q = 0.50 | q = 0.60 | q = 0.67 | q = 0.75
-- | -- | -- | -- | -- | -- | --
60 | 60 | 0% | 0% (*) | 5.7% (16) | 78% (0.02) | 100% (0.00)
100 | 100 | 0% | 0% (*) | 1.1% (102) | 68% (0.03) | 100% (0.00)
101 | 101 | 2.8% | 0% (*) | 0.46% (298) | 65% (0.03) | 97% (0.00)
111 | 111 | 17% | 0% (*) | 0.03% (4,586) | 47% (0.06) | 83% (0.00)
121 | 121 | 49% | 0% (*) | 0% (*) | 17% (0.22) | 51% (0.00)
131 | 131 | 81% | 0% (*) | 0% (*) | 1.7% (3.2) | 19% (0.00)
141 | 141 | 96% | 0% (*) | 0% (*) | 0.03% (216) | 4.0% (0.00)
148 | 148 | 99% | 0% (*) | 0% (*) | 0% (8,511) | 0.93% (0.00)
157 | 157 | 99.9% | 0% (*) | 0% (*) | 0% (*) | 0.09% (0.00)
170 | 170 | 100% | 0% (*) | 0% (*) | 0% (*) | 0% (0.10)

- **The depth gate is not finality.** At 11 and 101 confirmations the block is final 24% and 2.8% of the time.
- **About two hours of confirmations is a coin flip.** At 13 and 121 confirmations the block is final 46% and 49% of the time, and an attacker with twice the network's hashpower (67%) still has 20% and 17%.
- **A little longer closes the gap, and 1-minute blocks close it sooner.** A block is final 99% of the time at 23 confirmations today (230 minutes) and at 148 one-minute confirmations (148 minutes); 99.9% of the time at 26 and at 157.
The number of blocks found in two hours spreads by about 29% around 12 and by about 9% around 120, so on 1-minute blocks the count is about three times as sharp a clock.
- **Against half the network's hashpower or less the count hardly matters past the depth gate**: such an attacker has under 1% from 11 confirmations today, and nothing measurable from 60 one-minute confirmations.
- **Waiting takes a majority attacker's chance away; it does not make his attempt expensive.** He sees the two hours pass, and if he is ahead then and the recipient has not released, he publishes his chain and keeps its block rewards.
A failed attempt therefore costs him little, which is what the low ratios in brackets say: with three times the network's hashpower (75%) the ratio is 0.00 at every count up to 157 one-minute confirmations, while his chance falls from 97% at 101 to 0.93% at 148 and 0.09% at 157.

Two things follow for the choice of a policy.
Against an attacker with less than two thirds of the hashpower a confirmation count is a function of the value at risk and the hashpower assumed, and the tables above give it.
Against more than that, only finality protects, and the `Final at z` column is then the whole guarantee: an attacker of any size wins at most when the block is not yet final at release (the 75% column is already within a point of it from 121 confirmations on).
That guarantee assumes the honest chain keeps its cadence.
An attacker with that much hashpower can also mine on the honest chain, which makes confirmations arrive early without making the block any older; this is not modelled, and it is the reason a count alone cannot stand in for finality against him.
A service with that threat model should release on the node's finalization state, or on the two gates themselves: the depth, and two hours on its own clock since it first saw the block, followed by one more block.

For a service that releases on a confirmation count, 148 one-minute confirmations leave the block final 99% of the time; what is left is about 0.9% against an attacker with three times the network's hashpower and under 0.01% against one with twice as much.
At 157 confirmations the block is final 99.9% of the time and the first attacker has 0.09%.
Under today's rule the corresponding counts are 23 and 26 confirmations.
A service that waits 15 confirmations today, more than the 11 at which the depth gate is met, has the block final 68% of the time against 24%, and leaves a 67% attacker 6.8% against 41%.

#### Selfish Mining

Selfish mining (Eyal–Sirer, ["Majority is Not Enough"](https://arxiv.org/abs/1311.0243)) is the attack family behind most "faster blocks reduce the attack threshold" concerns, so it is worth specifying precisely rather than hand-waving.

**The model.** An attacker with hashpower fraction *q* withholds found blocks and reveals them to orphan honest blocks.
The protocol's resistance is captured by one parameter, *&gamma;*: the fraction of honest hashpower that, during a race between an honest block and the attacker's withheld block, ends up mining on the attacker's block.
The block-reward regime is assumed throughout: every block carries the same reward, so a miner's revenue is a function of block *count* alone; where that holds, the threshold below is a function of &gamma; only, and where it does not — the fee-dominant regime — block value is heterogeneous, &gamma; stops being the binding constraint, and the threshold must be re-derived.
The attacker's revenue exceeds their fair share when

*q* > (1 - *&gamma;*) / (3 - 2*&gamma;*)

Two properties of this threshold matter for this CHIP:

- **It is dimensionless.** *q* and *&gamma;* are fractions; the mining interval is normalized out of the model entirely. Difficulty adjustment rescales attacker and honest block rates equally, so it cancels from the revenue ratio. Target block time appears nowhere in the threshold.
- **&gamma; is set by the propagation race, not the mining interval.** *&gamma;* is decided in seconds: how quickly the attacker's block reaches honest miners relative to the competing honest block. That is a property of the attacker's network position and Sybil infrastructure, not of whether blocks target 10 minutes or 1 minute.

**How to check any "faster blocks ⇒ X% threshold" claim.** The threshold is invertible: a claimed profitable-attack threshold *q* corresponds to a single assumed value of *&gamma;*,

*&gamma;* = (1 - 3*q*) / (1 - 2*q*), for (*q* ≤ 1/3)

A claim that faster blocks reduce the threshold is therefore, exactly, a claim that faster blocks raise *&gamma;* from its present value — a network-position claim, not a block-time claim, and one that must be demonstrated rather than asserted. The canonical anchors:

| *&gamma;* | Selfish-mining threshold |
| -- | -- |
| 0 (honest first-seen) | 33.3% |
| 1/2 (random tie-break) | 25.0% |
| 1 (full Sybil control) | 0% |

Even the most favorable case (*&gamma;* = 0) is 33%, not 50%. "Majority is not enough" is a property of first-seen tie-breaking, not of the block interval — which is why the fixes target the rule rather than the clock. Eyal–Sirer's random tie-break forces *&gamma;* = 1/2 and lowers the threshold from 33% to 25%; the [deterministic tiebreaker](https://bitcoincashresearch.org/t/a-deterministic-tiebreaker-for-bitcoin-block-selection-enhancing-fairness-and-convergence/1532) research explores the same lever for BCH.

**What the threshold is and is not.** It is a threshold for *profitable revenue extraction and mining centralization* — a pool that exceeds it earns more than its fair share and rationally attracts more hashpower. It is **not** a threshold for double-spending, censorship, or reversing payments. Those attacks are governed by the whitepaper's confirmation analysis and by the parking/finalization bounds above; a selfish miner above this threshold still cannot double-spend a confirmed transaction.

**Adversarial propagation ("bad actor") concerns.** The specific vectors raised against faster blocks all reduce to variants of the same mechanism, and none is amplified by the block interval:

- **Withholding and strategic reveal.** The attacker controls when to publish and can delay arbitrarily; there is no protocol bound on this delay. The only cost of withholding is the risk that the honest chain overtakes during the delay, and that risk depends on the delay *relative to the block interval*. A delay of 10% of the interval gives the honest network roughly a 9.5% chance of finding a block during the delay (1 - e^(-0.1) ≈ 9.5%), whether 10% is 6 seconds (1-minute blocks) or 60 seconds (10-minute blocks) — and the block reward at stake scales down by the same factor. The optimal withholding strategy is invariant under a uniform rescaling of block time.
- **Poison transactions (novel, slow-to-validate payloads).** An attacker can fill their block with transactions that are expensive to validate, attempting to buy a head start on the next block while honest miners work through the block body. Two mechanisms bound this, and neither depends on block time:
  - **Worst-case validation cost is consensus-bounded.** BCH's VM limits and per-block signature-check limits cap the validation budget, so the attacker cannot make a block arbitrarily expensive to validate. This bound survives into a fee-dominated regime, where it becomes the primary defense.
  - **The CHIP rescales size and interval together.** Validation time is dominated by per-byte costs (script execution, signature checks, UTXO reads), and the block size limit drops 10x (32 MB → 3.2 MB) alongside the 10x interval reduction. The worst-case validation time for a full block therefore drops ~10x, keeping the *fraction of the interval* consumed by validating a worst-case block unchanged. The reward scales down by the same factor, so the validation cost per unit of reward is also invariant.

  Header-first mining additionally insulates honest miners from validation delay *today*, but that protection only holds while the coinbase subsidy dominates; in a fee-dominated regime it is the consensus-bounded validation budget and the linear rescaling, not header-first behavior, that keep the vector contained. The one component that does not scale — fixed network latency — is the same effect already analyzed under orphan rates and *&gamma;* above, and is not specific to this vector.
- **Strategic publishing to different miners.** This is *&gamma;* again — the propagation race, whose timescale is network latency, not the mining interval.

**Validity assumption.** The Eyal–Sirer analysis assumes propagation is negligible compared to the mining interval. At 1-minute blocks, propagation (seconds) is ~1–3% of the interval, versus ~0.1–0.3% at 10 minutes. Both sit comfortably inside the regime the model requires; the state machine does not break down at 1 minute.

**Direction of *&gamma;* under this CHIP.** Two effects pull in opposite directions and neither is settled enough to assign a number to: the fixed latency component becomes a larger fraction of the interval (mildly favoring a well-connected attacker), while block size drops 10x so honest blocks propagate faster in absolute terms, and the 10x finer cadence provides more independent samples per unit time. The difficulty/coinbase ratio is unchanged, so the economic payoff per successful selfish-mined block is unchanged.

**What actually bounds the attacker.** Selfish mining confers a revenue edge; it does not by itself reverse payments or split the chain. The attacks that harm users are bounded by the tick-scaled parking and finalization thresholds, under which the fork-matching model's thresholds *rise*: hash needed for 50% success rises from ~47% to ~57%, and hash needed for 10% success rises from ~29% to ~45% (see [Security Against Parking Chain Split](#security-against-parking-chain-split)).

**Bottom line.** Under the Eyal–Sirer assumptions — uniform per-block reward, non-atomic miners, vanilla selfish mining — the threshold is a function of *&gamma;*, connectivity and tie-breaking, not of target block time, and any claim that faster blocks reduce it under those assumptions must demonstrate that faster blocks raise *&gamma;*.
The uniform-reward assumption is what makes this a *&gamma;*-only statement, and it is the assumption Carlsten et al. relax: in the fee-dominant regime a selfish miner can profit with arbitrarily low hashpower and arbitrarily poor connectivity by choosing which blocks to withhold based on their fee content, so *&gamma;* is no longer the binding constraint.
That regime is characterized in [The Fee-Dominant Regime](#the-fee-dominant-regime-undercutting-and-tie-breaking), including its distance from today's regime and the ways this proposal either preserves or improves its properties.
Until fees dominate, the honest-baseline orphan-rate cost (0.4–1.1% under observed mempool-sync conditions, up to 1.95% in the full-download stress case) remains the only item of this class that the CHIP actually changes.

#### The Fee-Dominant Regime: Undercutting and Tie-Breaking

Everything above assumes miners are paid a uniform block reward, so revenue is a function of block *count* alone.
Carlsten et al. ([Carlsten M., Kalodner H., Weinberg S.M., Narayanan A., "On the Instability of Bitcoin Without the Block Reward", ACM CCS 2016](https://doi.org/10.1145/2976749.2978408)) show that assumption is load-bearing: once transaction fees dominate the coinbase, block value is no longer uniform and a richer strategy space opens up.
Three findings are relevant here:

- **Petty-compliant tie-breaking.** "First seen" is client policy, not consensus.
Once fees dominate, a miner is strictly better off breaking a same-height tie in favor of the block that *claimed the fewest fees*, because that leaves more for their own block.
Benign on its own, it is the coordination prerequisite for what follows.
- **Undercutting.** If a block's own fee content `Gap_H` exceeds the fees accumulated since it was mined (`Rem(Most_H)`), a miner is better off forking its parent and re-mining the same height with a *smaller* block than extending it.
The fork must leave more unclaimed than the incumbent to win the tie-break, so it can never be the fuller block.
Which side wins is decided by how petty-compliant miners tie-break, not by chainwork.
Their Theorem 5.1 and Section 5.5 establish that once at least a third of hashpower is petty-compliant, a Lambert-W-shaped fee-claiming function is a best response, and that the resulting equilibrium leaves a transaction backlog growing as Θ(√n).
- **Mining gaps.** With no block reward, expected reward in the instant after a block is zero while electricity cost is not, so a miner idles until fees re-accumulate.
Effective hashrate degrades by `1/(1+pk)` and the rig count needed to deliver a given fraction of maximum supportable effective hashrate blows up proportionally.
The paper assumes instantaneous toggling and concedes that doing so every interval "may be practically infeasible"; that hedge is now dated, since Luxor's LuxOS curtails a miner to ~25 W in under 5 seconds and restores it in under 10 seconds ([D-central's LuxOS Firmware Guide](https://d-central.tech/luxos-firmware-guide/)), though site-wide ramp remains slow (10–15 minutes across 27 modular data centers at Soluna) because of shared electrical infrastructure ([LuxOS case study](https://luxor.tech/case-studies/luxos-soluna-case-study)).

**Why the undercutting surface does not change.** The paper's model is dimensionless: fees arrive at rate 1 per block interval, a block is found every 1 interval, block value is exponential with mean 1.
Rescaling the target interval `t → t/k` while holding total hashrate, fee arrival per unit wall-clock, and throughput constant divides every fee quantity and every work quantity by `k`, leaving every ratio in the paper unchanged: `Rem`, `Gap`, the argument to `f(·)`, `p` as cost per interval, and `β` as a value cutoff.
The same coinbase-per-hour and the same cost-per-hour are in play, so the same strategies are profitable by the same margins; only block counts change.

| Quantity | Scaling | Direction |
|---|---|---|
| Undercut / petty-compliant decisions per unit of chainwork | invariant | no change |
| Temptation window, in blocks | invariant | no change |
| Temptation window, in wall-clock | ÷ k | 10x shorter |
| Extra wait per undercut confirmation | ÷ k | 10x shorter |
| Θ(√n) backlog delay at fixed wall-clock horizon | ÷ √k | ~3.2x shorter |
| Chain advance rate, as a fraction of target | invariant | no change |

**Our limit bounds the worst case, but only where it binds.**
The paper analyzes an unconstrained block size, where miners can always include every available fee; a size limit can only suppress the undercut trigger, since it caps the tip's own fee content while leaving a truncated remainder in the pool the trigger compares against.
That is the axis the paper's own caveat points at when it notes that a binding constraint would leave its qualitative results intact but with the quantitative impact "mitigated", so our exposure is bounded above by its model rather than equal to it.
The bound is not tight in steady state, though: ABLA deliberately maintains headroom, settling at roughly **2.2–2.3x** average block size (the ABLA CHIP's scenarios 17 and 18, in [Evaluation of Alternatives: Based on Past Blocksizes](https://gitlab.com/0353F40E/ebaa#based-on-past-blocksizes)), which leaves the limit binding only on intervals beyond ~2.2x the mean — about `e^−2.2 ≈ 11%` of them under exponential intervals.
The headroom ratio is invariant under this proposal's rescaling, so whatever mitigation exists is a property of ABLA's configuration and survives the change rather than depending on the target time.
The paper also finds the equilibrium mildest for atomic miners, since a miner can still win outright by finding two blocks in a row.

**Where faster blocks do help: the mining gap.** Every other surface above is scale-free, but the mining gap is not, because it pits an interval-proportional gain against a fixed physical cost.
The gap a miner must wait out before mining becomes profitable again is `p·c` intervals, and because effective hashpower is capped at `c ≤ 1/p`, that gap is bounded at roughly one interval — so in wall-clock terms it cannot exceed the target time and shrinks tenfold when the target does.
The cost of toggling does not shrink with it: per-miner curtailment and recovery take roughly 15 seconds round-trip (~5 s down, ~10 s up), and site-wide ramp is minutes, both being properties of hardware and shared electrical infrastructure rather than of block cadence.
At the 60-second target the fixed cost is a material fraction of a gap that can never exceed 60 seconds, whereas at 600 seconds it is a rounding error against a gap that can run to 600, so a strategy that is marginal under the paper's idealized zero-latency assumption becomes uneconomic in practice.
This is a genuine argument in favor of faster blocks, and it rests on real-world engineering limits rather than on the theory the paper develops.

**What bounds the risk.** Three things.
First, this is not today's regime and not an imminent one: under the [subsidy schedule](./readme.md#block-subsidy), the coinbase does not become negligible for at least a few decades, and this proposal leaves issuance per hour unchanged.
Second, both undercutting and petty-compliant tie-breaking are coordination attacks rather than chainwork attacks — they require a third of hashpower to *change its tie-break policy* — and we are not aware of a documented instance of either on a live chain in the decade since publication.
Third, the paper's own prescription, permanent inflation to keep the block reward non-negligible, would break the 21M cap, which is not open to this or any BCH CHIP.

**Relationship to the rest of this document.**
[Tie Breaker Rule](#tie-breaker-rule) describes the first-seen rule, and the analysis above depends on it.
Parking is not a different kind of object: it is a chain-selection policy in the same sense that first-seen is, so it is the same thing the coordination attack targets rather than a barrier standing in front of it.
A miner willing to deviate from first-seen is equally willing to deviate from the parking out-work requirement, and swapping in a fee-minimizing criterion is the same move Theorem 5.1 already models — parking decides which tip wins a tie, but the choice of tie-break rule stays a miner-local policy that a third of hashpower can switch.
Parking therefore does not raise the cost of undercutting; it relocates the knob, and everything the analysis above says about first-seen applies to it verbatim.
This holds for pure undercutting, which never diverges deeper than one block and so never reaches the parking penalty at all; the 2x region would bind only if undercutting were compounded with withholding to build a private fork, and the paper explicitly excludes that combination from its model.

#### Timewarp Attacks

##### Timewarp with Original Bitcoin DAA

The classic timewarp attack on Bitcoin's original DAA exploits two properties: intermittent sampling and boundary discontinuity.
Adjustments are done every 2016 blocks by taking timestamps just from the start and end of each interval.
The intervals do not overlap: each window's start point is the block immediately after the previous window's end point.

... 2014  **2015**\]  \[**2016**  2017  ...  4030  **4031**\]  \[**4032**  4033  ...  6046  **6047**\]  \[**6048** 6049...

The ends of adjustment windows are spaced 2016 blocks apart, but each window actually spans 2015 block intervals so they do not link up by having a shared point.
This means that whoever can manipulate just those 2 blocks' timestamps can disproportionately affect the next window's difficulty.

Block timestamps are bounded by median-time-past (MTP) and future time limit (FTL), but only FTL advances in real-time (in Bitcoin, 2 hours ahead of the node's own clock; Bitcoin Core removed network-adjusted time in v27.0).
Setting the start or end to FTL while keeping the other end honest could adjust difficulty only by 2/336 (~0.6%).
If MTP is honest it will typically lag behind real time by ~1 hour, so sticking start or end to MTP could adjust difficulty only by 1/336 (~0.3%).
This means that a minority miner getting lucky with one or both timestamps can't do much: the best he can hope for is a ~0.9% move in the desired direction.

However, with enough dishonest hashpower MTP could be frozen in time even if end points are being set to FTL because one timestamp doesn't change the median.
This enables manipulations for maximum adjustment (by a factor of 1/4 or 4).
The extreme increase can be done in one window, but the extreme reduction relies on freezing the clock across windows, long enough for MTP to lag whole days behind real time.
That would require a sustained 51% attack, because any honest streak of 6 blocks can reset the frozen clock to the correct time and undo all the malicious work.
A lucky dishonest streak of 6 blocks could only increase MTP's lag by 1 hour, so a short burst of hashpower can't do much: it must be sustained long enough for it to have any meaningful impact.

##### Timewarp with Bitcoin Cash ASERT DAA

BCH's ASERT difficulty adjustment algorithm eliminates both vectors.
It samples every block rather than only window endpoints, and measures distance from a fixed anchor block rather than relative changes between consecutive blocks or windows:

difficulty<sub>n+1</sub> = difficultyAtActivation &times; 2<sup>(scheduledTimestamp - timestamp<sub>n</sub>) / &tau;</sup>

This "absolute schedule" approach contrasts with "relative" algorithms such as moving averages of past N intervals.
MTP can still be frozen while the chain advances, but each frozen-timestamp block simply sets the difficulty appropriate to its (manipulated) timestamp rather than allowing a compounding reduction.
Likewise, a single block with an honest timestamp restores the difficulty to its correct value.
Only the current block's timestamp affects the next block's difficulty, so manipulation is bounded by what MTP and FTL allow for that single block.
This proposal re-expresses the schedule in ticks ([Difficulty Adjustment Algorithm](./readme.md#difficulty-adjustment-algorithm-daa)) and leaves the timestamp term and &tau; unchanged.

BCH's ASERT &tau; parameter has been set to 172800 seconds (2 days), meaning that every 2-day deviation from ideal will adjust difficulty by a factor of 1/2 or 2.
Starting from an honest baseline, a block stamped &Delta; seconds behind real time sets the next block's difficulty to 2<sup>&Delta;/&tau;</sup> of baseline, one stamped &Delta; seconds ahead sets it to 2<sup>-&Delta;/&tau;</sup>, and one with an honest timestamp sets it back to baseline:

| Bound | Today (10-minute blocks) | CHIP (1-minute blocks) |
|---|---|---|
| Lower: MTP + 1, the earliest admissible timestamp (six intervals less one second behind ideal) | &Delta; = 3,599 s: +1.45% | &Delta; = 359 s: +0.14% |
| Upper: FTL | &Delta; = 7,200 s: -2.85% | &Delta; = 720 s: -0.29% |

However, if miners freeze MTP, the lower bound keeps exponentially increasing with each block (~0.24% per 10-minute block or ~0.024% per 1-minute block), reaching +100% from baseline after 2 days regardless of target block time.

There is little to gain from these manipulations, which likely explains why we do not observe significant deviations.
If a miner lies toward MTP, he raises difficulty for everyone; if he lies toward FTL, he lowers it for everyone.
Neither direction provides a relative advantage.
A miner could theoretically exploit artificial volatility by timing his hashpower to coincide with low-difficulty periods he helped create, but this requires precise coordination and offers marginal benefit at best.

**Can a 51% adversary freeze MTP?**

A 51% adversary could freeze MTP by setting timestamps to MTP+1 on his blocks.
Mining 5 of every 11 blocks this way does not freeze MTP: with five frozen stamps the median is the sixth-smallest value in the window, which is the oldest of the six honest blocks, so MTP still advances.
Freezing takes six of every eleven.
If six are sustained then difficulty could be set much higher than what normal boundaries allow.
With Bitcoin's original DAA, freezing the clock could be done for free because intermediate timestamps don't affect difficulty.
But with ASERT, freezing the clock becomes costly because it progressively increases difficulty, making such mining less and less profitable.

But what if that is the intent?
What if the attacker is ready to burn money to disrupt the network by slowing it down and making mining less profitable for everyone?

He must mine at least 6 of every 11 blocks at increased difficulty to maintain the freeze (since 6 blocks shift the median), while mining not more than 5 at decreased difficulty.
He must also time his tip publication so the honest network always faces the increased difficulty.
This does not change reorg dynamics: the tip with more chainwork will win, be it 10 blocks with normal difficulty or 5 blocks with double difficulty.
However, the honest network only needs to mine 1 block at increased difficulty to set the timestamp back to real time, restoring normal difficulty.
From there, they can race to mine 5 more blocks to advance MTP past the frozen point; honest timestamps suffice, since the frozen point is in the past.
Meanwhile, the attacker must mine 4 blocks at MTP to accumulate enough chainwork to compete with 6 honest blocks.
The attacker cannot mine at baseline difficulty because setting an honest timestamp would itself help advance MTP, defeating the freeze.
Because of that, the attacker faces a chainwork handicap: he must produce 8D of chainwork (4 blocks at double difficulty) to overcome the defenders' 7D (one block at double difficulty, and 5 blocks at baseline difficulty).
Since defenders are mining at lower difficulty, they produce blocks faster and are more likely to publish a winning tip first.

The attack is self-defeating: the attacker must expend more work while defenders produce blocks faster, making sustained disruption impractical.
None of it depends on the FTL.

**Can miners collude to mine at FTL to reduce difficulty and temporarily increase payouts?**

Starting from a normal baseline, all miners could decide to stamp their blocks at the FTL, reducing difficulty by 2.85% today and by 0.29% under this proposal.
The gain is short-lived.
Their timestamps would sit a fixed distance ahead of real time, but blocks would be arriving faster, thus influencing the `scheduledTimestamp` part of ASERT's calculation.
Difficulty would start returning to baseline, and after 2 days it would return half way, continuing the exponential decay until it returns to baseline.
The result would be normal difficulty with block timestamps close to FTL.
Miners are then stuck: their timestamps cannot advance further (FTL is a ceiling), so they have no room for additional reductions.
Mining at FTL is also risky, because acceptance depends on the receiving node's clock: a block stamped at the miner's own limit is refused by every node whose clock is behind the miner's.

Returning is not immediate either, because MTP now sits ahead of real time and timestamps must exceed it.
Timestamps can drop at once from the FTL to MTP+1, five block intervals lower, and must then stay just above MTP, which does not fall, until real time has passed it.
From then on timestamps can be honest again, and with the clock set straight difficulty sits above baseline by as much as the timestamps were pulled back, then decays back to baseline.

| | Today (10-minute blocks) | CHIP (1-minute blocks) |
|---|---|---|
| Timestamps ahead of real time while colluding | 120 min | 12 min |
| Initial difficulty reduction, 2<sup>-FTL/&tau;</sup> | -2.85% | -0.29% |
| Time until timestamps can be honest again | ~70 min (~7 blocks) | ~7 min (~7 blocks) |
| Difficulty once the clock is set straight, 2<sup>FTL/&tau;</sup> | +2.93% | +0.29% |

Either way, this would make mining on the way back less profitable.
The manipulation would not provide any additional profit; miners would just be borrowing it and returning it.
Or, if mining indefinitely at FTL, they'd be rolling over their "debt", but they couldn't "borrow" more than the FTL allows, 2.85% today and 0.29% under this proposal, and the price would be somewhat riskier mining.
There is not much to gain by doing this, and it only creates coordination risks, which is probably why we do not see it happening.

**Impact of This Proposal on Timewarp Resistance**

Neither faster blocks nor the lower FTL weaken ASERT's resistance to timewarp attacks.
The fundamental protection comes from ASERT's absolute scheduling: each block's difficulty depends only on its timestamp relative to the anchor, not on window boundaries or relative intervals.
This property is independent of target block time and of the FTL.

Both bounds on a single timestamp tighten tenfold.
The lower bound (MTP) stays closer to real time because the 11-block window spans ~10 minutes instead of ~100 (~+0.14% versus ~+1.45%).
The upper bound (FTL) drops from 2 hours to 12 minutes (-0.29% versus -2.85%).
Recovery from a period of mining at FTL takes ~7 minutes instead of ~70.
The cost structure for attackers remains unfavorable: freezing MTP still increases difficulty progressively, and defenders still produce blocks faster when mining at lower difficulty.

[Independent research](https://github.com/zawy12/difficulty-algorithms/issues/30) has suggested that these boundaries should be tighter still (monotonic block time, FTL much smaller than target block time) to avoid selfish mining scenarios where miners exploit timestamp flexibility to gain unfair advantages.
This proposal does not go that far: the FTL is twelve block intervals before and after, and MTP remains the median of 11.

#### Timejacking Attack

The subjectivity described in [Future Time Limit and Network-Adjusted Time](#future-time-limit-and-network-adjusted-time) is exploitable today, and was identified in 2011 by Alex Boverman in [Timejacking & Bitcoin](http://culubas.blogspot.com/2011/05/timejacking-bitcoin_802.html).
The attack needs no consensus rule broken and no majority of hashpower; it needs only that one node's notion of "now" be moved away from everyone else's.

**Today.**
The attacker must get addresses it controls dialed by the victim early in the victim's uptime, since only [outbound connections are sampled](https://gitlab.com/bitcoin-cash-node/bitcoin-cash-node/-/commit/99146608de09e5208ca1811a3b06bd1fd141b288) and a long-running node's estimate is frozen.
If it pushes the victim's network-adjusted time back by the full cap, the victim's FTL sits 70 minutes below the honest network's.
A block stamped inside that window, by the attacker or by a miner whose own offset is skewed forward, is accepted by the network.
The victim refuses that block until its own bound passes the block's timestamp, and cannot connect any descendant meanwhile.

**Under this proposal** the mechanism is gone: the limit is read from the node's own clock and no peer report enters it, so an attacker has nothing to supply.
This holds from the release that implements it, not only from activation.
Moving a node's notion of time then requires moving its clock, by attacking its time source rather than its peer connections.

What remains is the node's own clock error, with a smaller tolerance: a node whose clock is more than 720 seconds slow is in the victim's position without any attacker.
It refuses the newest blocks until its clock is corrected, and the refusal is not a verdict on the block: every check runs before the header is entered into the block index, so a refused header leaves no trace and becomes acceptable once the node's bound passes it.
Its peers are relaying valid headers, so the proposal requires that a node not penalize them for the headers it refuses on this ground ([Future Time Limit and Network-Adjusted Time](./readme.md#future-time-limit-and-network-adjusted-time)).

A node held behind long enough can still be fed, and finalize, a chain the network does not follow.
That is a pre-existing property of finalization's weak subjectivity ([Block Finalization](#block-finalization)), it now requires the node's own clock to be wrong, and the same passive local check detects it: any observed alternate block below the finalization horizon is the signal.

#### Orphan Rate Impact on Attack Scenarios

In sustained attack scenarios such as 51% censorship, the attacker mines a single chain with zero internal orphan rate, while defenders may experience orphans among themselves as they race to extend the honest tip.
This creates a small asymmetry favoring the attacker.

With a 1% orphan rate among defenders, a 51:49 hashpower ratio shifts to approximately 51.25:48.75 in effective block production.
At 2% orphan rate (our tolerable threshold), the ratio shifts to approximately 51.5:48.5.

This effect is negligible in practice.
The fundamental dynamics of 51% attacks remain unchanged: the attacker must still command majority hashpower, and defenders retain the strategic advantages described above (ability to switch tips, sprint for parking, coordinate response).
The modest orphan rate increase from faster blocks does not meaningfully alter the security calculus.

#### Variance Symmetry: Reduced Variance Favors the Defender

A recurring objection is that the variance reduction this CHIP touts as a benefit "cuts both ways": if confirmation times become more predictable, an attacker's costs and outcomes become more predictable too, and a rent-a-hash adversary can bound the cost of a reorg more accurately. The objection is correct as far as it goes, and it is worth stating plainly rather than arguing around: variance reduction is symmetric. But the symmetry is not neutral.

**Variance is the underdog's weapon.** In any race between an attacker with hashpower fraction q and the honest network with 1-q, the minority party can only win by getting lucky. The favorite wins in expectation; the underdog wins only through the variance of the race. Reducing variance therefore transfers advantage from the underdog to the favorite. In every sub-majority attack scenario — shallow double-spends, parking-split initiation, sniping with less than half the hash — the attacker is the underdog and the honest network is the favorite. Reduced variance makes the attacker's lucky streak less likely and makes the honest majority's win more reliable.

This is the same concentration effect the fork-matching race quantifies above: at equal wall-clock to finalization, the 1-minute scheme's fork-matching curve is never above the 10-minute curve and is visibly below it from roughly 14% to 88% hashpower, with the 10%-success threshold rising from ~29% to ~45% and the 50%-success threshold from ~47% to ~57%. The "predictability" an attacker gains is the predictability of losing.

**Predictable attack costs are symmetric.** An attacker renting hash for a fixed window can predict their block count more accurately with 1-minute blocks — but so can the honest network, and the race outcome is governed by relative hashpower, not by either party's absolute count. More events per unit time means the law of large numbers applies sooner, and the law of large numbers favors the majority. The only party whose outcome becomes more predictable in a useful way is the party that was going to win anyway.

**Cheaper individual disruptions are an artifact of counting blocks instead of work.** Reorging one 1-minute block costs 1/10th the hashwork of reorging one 10-minute block, but the block being reorged carries 1/10th the transactions and value at constant throughput. The cost to reverse a given transaction at a given chainwork is invariant: the attacker mines 10x more blocks at 1/10th the work each. What changes is granularity — ten small disruptions instead of one large one — and the wall-clock time each race takes to resolve, which is shorter. An attacker who wants the same total disruption pays the same total cost.

**Fixed-size "juicy" targets are the one real exception.** A transaction or output whose absolute value does not scale with block time — a segwit-recovery-style anyone-can-spend, a single whale fee — becomes 10x more attractive relative to the coinbase, because the coinbase shrinks while the target does not. This is conceded in [Security Against Targeted Tip Rewrite (Sniping)](#security-against-targeted-tip-rewrite-sniping): at one confirmation the absolute fee threshold for a profitable snipe drops a little more than 10x (for a pool with 40% of the hashpower, from ~4.1 BCH to ~0.37 BCH). Against that, the advantage lasts a few confirmations (ten minutes after the target was mined the same pool needs ~689 BCH, against ~21 BCH today), fees of the size that pays today are rare (4 blocks since the 2017 fork carried at least 4.1 BCH of fees, the last 4.6 years ago; at the 0.37 BCH that pays the same pool under the CHIP's rule the count is 404; see the [fee census](./extras/fees/readme.md)), and the 2x lock-in at ~40 minutes still bounds any attempt that goes deep. Below the lock-in the CHIP's rule asks for less extra work than today's (see [Block Parking Interaction With Faster Blocks](#block-parking-interaction-with-faster-blocks)). For steady-state fee sniping, where the target is a block's worth of ordinary fees, the target scales down with the block and the ratio is invariant.

**False confidence is a transition risk, not a steady-state property.** A 1-minute confirmation is a weaker synchronization point than a 10-minute one, and the CHIP does not hide this. The risk that an application treats it as equivalent is exactly the confirmation-misread case analyzed in [Silent Assumptions](./readme.md#silent-assumptions): the `confirmations_ticks` field exists so a service can express the chainwork it actually intended, and the chipnet run ahead of mainnet exists so misreads surface before they can cost money. A service that scales its confirmation count 10x gets the same chainwork with less variance; a service that does not scale is making a policy choice with its eyes open, not being tricked.

**What this means for the "it is just a re-expression" reading.** In the invariant dimensions — throughput, coinbase per hour, chainwork per hour, attack cost per unit of chainwork — the objection is right: 1-minute blocks are a re-expression of 10-minute blocks, and the CHIP does not claim otherwise. In the variant dimensions — user wait-time variance, confirmation granularity, and the underdog's variance advantage — the change is real, and it points in the defender's direction. The honest summary is: faster blocks do not buy more security per hour against a majority attacker (nothing does, short of more hashpower); they buy better user experience, finer confirmation granularity, and a measurable reduction in the sub-majority attacker's odds — at the cost of a higher orphan rate and a one-time transition.

#### The Temporary-Majority Regime: Variance Is Not the Defense

The argument above assumes the attacker is a sub-majority underdog. On a minority SHA256d chain — BCH is roughly 0.3% of global SHA256d hash — that assumption is not guaranteed: an attacker can rent enough hash to *temporarily become* the majority. In that regime the variance symmetry flips, and reduced variance makes the attacker's win more reliable, not less. The objection is correct there, and it is worth saying so plainly. What does not follow is that faster blocks make the chain more attackable, because the defense in this regime is not variance at all. It is three things, all invariant under the block-time change:

- **Defensive reinforcement.** Honest miners who mine both BTC and BCH can redirect hash to BCH in response to an attack — the 2018 hash war is the precedent — and any party exposed to the chain can subsidize mining at a loss with no on-chain trace of who paid (see [Hashpower Scarcity](#hashpower-scarcity)). The attacker therefore cannot predict how much defensive hash will materialize, nor who is underwriting it. Their "predictable cost" is predictable only in isolation; the race outcome is not, because the defender's hash is an unobservable variable. The variance that protected the chain in the sub-majority regime — block-race luck — is replaced in this regime by variance in *who shows up to defend*, and that variance is not reduced by faster blocks.
- **Parking and finalization are chainwork-scaled.** A temporary majority must be *sustained* through the ~40-minute parking lock-in and the ~120-minute finalization gate to do structural damage. Renting majority hash for a few minutes reorgs a few shallow blocks; it does not reach the lock-in, and shallow reorgs are absorbed as noise. The attacker's window is short — rented hash burns money — and the defender's reinforcement only has to arrive before the lock-in, not before the first block.
- **Cost per hour is unchanged.** The coinbase offered per hour is invariant under this CHIP, so holding majority hash costs the attacker the same per hour and buys the same grief per dollar. Temporary majority is a rate problem, not a one-shot problem, and the rate is set by hashrate and coinbase — neither of which this CHIP changes.

So the honest summary is: reduced variance favors the favorite, and on a minority chain the attacker can sometimes *be* the favorite. But the defenses that matter in that regime — reinforcement, chainwork-scaled parking/finalization, and the per-hour cost of holding majority — are all invariant under the block-time change. Faster blocks neither create nor amplify the temporary-majority problem; they only change how the race resolves once it is underway.

### Network Partitions

A network partition occurs when a subset of nodes becomes temporarily unable to communicate with the rest of the network, creating isolated groups that continue mining independently.
When the partition heals, the groups must reconcile their divergent chains, with the shorter chain abandoned in favor of the longer one.

#### Interaction with Parking and Finalization

The severity of a partition depends on its duration relative to parking and finalization thresholds.
Under normal conditions (hashpower matching difficulty), the thresholds are given by the table below.

**Table: Partition Duration Thresholds Under Normal Conditions**

| Threshold | 10-minute blocks | 1-minute blocks | Wall-clock time |
|-----------|------------------|-----------------|-----------------|
| Parking 2x lock-in | 4 blocks | 40 blocks | ~40 min |
| Finalization minimum-depth floor | 10 blocks | 100 blocks | ~100 min |
| Finalization aging gate | 120 min | 120 min | ~120 min |

Auto-finalization fires on `max(depth, age)`, so under normal cadence the 120-minute aging gate binds and finalization occurs at ~120 minutes in both regimes.

If hashpower is split, both tips become slower, extending the runway to parking and finalization.
In that scenario, reduced hashpower pushes time-to-depth above the 120-minute aging gate, so the depth gate binds instead.
ASERT lowers each branch's difficulty while it runs behind schedule, which shortens both waits; the figures below include that relief.
Because the parking lock-in (2,400 ticks) and the finalization depth floor (6,000 ticks) are both chainwork-scaled, the lock-in falls at the same wall-clock time in both block-time regimes (4 blocks against 40).
Conflicting finalization needs one block beyond the depth, because the first block's own interval does not count (11 blocks against 101), so under 10-minute blocks it comes about one weaker-branch block interval later (about 18 minutes at 49:51).
Both gates are read against the weaker branch, so that is the clock the table uses, at 1-minute blocks.

**Table: A split partition's timeline, on the weaker branch**

| Split | Partition start → 2x lock-in | 2x lock-in → finalization | Total to conflicting finalization |
| -- | -- | -- | -- |
| 10:90 | 384 min | 530 min | ~914 min |
| 33:67 | 120 min | 179 min | ~299 min |
| 49:51 | 81 min | 122 min | ~204 min |

The two columns are legs of one clock, not two estimates of the same thing: the second is incremental, so the pair adds, up to rounding, to the absolute time from partition start to conflicting finalization.
Both are derived on the weaker branch's own clock with the ASERT relief it earns while it runs behind schedule, for a branch of share $s$ mining $u$ blocks: its lateness $z$ against the 60-second schedule satisfies $\mathrm{d}z/\mathrm{d}u = 60\,(2^{-z/\tau}/s - 1)$ with $\tau = 172{,}800$ seconds, giving $w = \tfrac{1}{s} + (1 - \tfrac{1}{s})e^{-ku}$ with $k = 60\ln 2/\tau$, and $T = 60u + \tau\log_2 w$ seconds.
The lock-in is at $u = 40$ and finalization at $u = 101$: the first block of the branch finalizes once 100 more blocks (6,000 ticks) are on top of it.
They are not the output of the [Partition Healing Model](#partition-healing-model), which has no difficulty adjustment and therefore reaches the same depths later (about 206, 306 and 1,010 minutes at 49:51, 33:67 and 10:90); its percentages are what compare the two rules, and this table is only about how much wall-clock time a split costs.

**The response window.** On an unpartitioned chain finalization fires on the 120-minute aging gate, 80 minutes after the 40-minute lock-in, so operators have about 80 minutes between the two.
A partition stretches that, because the weaker branch mines more slowly: once the 2x lock-in is visible — the point at which both tips see each other as parked outright and neither yields without double work — a 49:51 split leaves about 122 minutes before conflicting finalization.
That is the worst case for planning, because the near-even split is both the one that most needs intervention and the one with the shortest window; more uneven splits leave longer (179 minutes at 33:67, 530 at 10:90) but are also the ones the stronger side out-works without help.

What happens on reconnection follows from the unparking rule, applied by each side to the other's chain:

**Short partitions (the weaker side is below the parking lock-in):** The weaker side switches as soon as the stronger chain carries more than 12.5% more work than its own (25% or 33% at today's depths 2 and 3).
This usually happens before the weaker side reaches the lock-in, less reliably the closer the split is to even (in the model, after 60 minutes 10.15% of even and 1.95% of 60/40 splits do not heal); its transactions return to the mempool.

**Medium partitions (the weaker side is past the parking lock-in but not finalized):** The weaker side switches only once the stronger chain carries more than twice its work.
With less than a third of the hashpower the weaker side is out-worked two to one in expectation and resolution is automatic; with more than a third it is not, both sides keep extending their own chains, and the split escalates toward finalization unless luck or an operator intervenes.
The weaker chain still has an objective disadvantage, and its operators are expected to manually unpark the dominant chain to resolve the split.

**Long partitions (exceeding finalization):** Each side has finalized conflicting blocks.
Automatic reconciliation is impossible, requiring manual intervention to invalidate one side's finalized blocks.
The weaker chain still has an objective disadvantage, and its operators are expected to manually invalidate their finalized blocks to resolve the split.

#### Partition Healing Model

The one-third and 8/17 shares above are arithmetic on expected rates; how often luck beats them was estimated with a Monte Carlo model ([source](./extras/unparking/partition.py)).
In the model a group holding a given share of the hashpower is cut off for a given time and then reconnected; each side extends its own tip, switches to the other when the unparking rule allows, and can no longer switch once it has finalized (6,000 ticks of depth and 2 hours).
At the healing instant both tips are delivered once: only the side behind on work re-tests then — a delivered tip enters the candidate set only if its work is at least the receiver's tip — and after that a group re-tests the other tip whenever it is extended.
A trial counts as failed if both sides finalize before either switches.
The model has no difficulty adjustment (each side mines at its share of the pre-partition rate throughout), counts every block as equal work, and has no propagation delay and no operator action.
Each cell is 50,000 trials (standard error at most 0.22 points).
Its percentages compare the two rules under the same simplifications; they are not forecasts.

<p align="center"><img src="img/partition_split.png" width="1000"></img></p>

**Figure:** Probability that a partition ends in conflicting finalization, by partition duration, for three hashpower splits: today's rule on 10-minute blocks against the CHIP's rule on 1-minute blocks.

| Partition | 50/50 today | 50/50 CHIP | 60/40 today | 60/40 CHIP | 70/30 today | 70/30 CHIP |
|---|---|---|---|---|---|---|
| 20 min | 0.28 | 0.01 | 0.18 | 0.00 | 0.05 | 0.00 |
| 40 min | 4.66 | 1.42 | 3.28 | 0.24 | 1.09 | 0.00 |
| 60 min | 15.64 | 10.15 | 11.19 | 1.95 | 3.72 | 0.01 |
| 75 min | 26.41 | 28.31 | 19.44 | 6.52 | 6.32 | 0.04 |
| 80 min | 30.16 | 39.01 | 22.33 | 10.94 | 7.39 | 0.09 |
| 90 min | 37.63 | 66.95 | 27.61 | 27.22 | 9.14 | 0.42 |
| 95 min | 40.57 | 79.12 | 30.34 | 39.50 | 10.01 | 0.75 |
| 100 min | 44.78 | 88.37 | 32.90 | 51.36 | 10.85 | 1.24 |
| 120 min | 56.81 | 99.51 | 41.68 | 83.62 | 13.94 | 3.04 |

**Table:** Percent of partitions ending in conflicting finalization, by duration and hashpower split.

The CHIP's rule heals short partitions better than today's, and long ones worse when the weaker side holds more than about a third of the hashpower:

- At an even split it is better up to 70 minutes and worse from 75 minutes; at 100 minutes it fails 88.37% of the time against today's 44.78%.
- At 60/40 it is better up to 90 minutes and worse from 95 minutes.
- At 70/30 it is better at every duration examined, 20 to 120 minutes.

The crossover is model-sensitive at the margin: without the one-shot delivery at healing — re-testing on extension only, the steady-state case — the even-split crossover sits at 75–80 minutes and the 60/40 one at 90–95. The delivery variant tabulated here is the faithful one, and the difference is a few minutes, not a change of shape.

The crossover comes about where the weaker side reaches the lock-in before the partition ends.
Both rules then demand 2x at the same wall-clock depth, but today's requirement is a lead of 5 ten-minute blocks, which luck still delivers fairly often, while the CHIP's is a lead of 41 one-minute blocks, which it rarely does.
The tail follows from the gap between the 2,400-tick lock-in and the 6,000-tick finalization depth: healing partitions of that length would require moving the lock-in closer to finalization, and this proposal keeps the 40-minute mark.

<p align="center"><img src="img/partition_by_share.png" width="1000"></img></p>

**Figure:** Probability that a partition ends in conflicting finalization, by the weaker side's share of the hashpower, for partitions of 60, 120 and 240 minutes. The dotted lines mark the even-money shares 1/3 and 8/17.

| Weaker side's share | 60 min today | 60 min CHIP | 120 min today | 120 min CHIP | 240 min today | 240 min CHIP |
|---|---|---|---|---|---|---|
| 50% | 15.64 | 10.15 | 56.81 | 99.51 | 85.64 | 100.00 |
| 40% | 11.19 | 1.95 | 41.68 | 83.62 | 66.57 | 97.32 |
| 35% | 7.51 | 0.26 | 27.83 | 38.00 | 46.35 | 59.35 |
| 33.3% | 6.12 | 0.09 | 22.40 | 20.86 | 38.84 | 36.23 |
| 30% | 3.72 | 0.01 | 13.94 | 3.04 | 25.46 | 6.31 |
| 25% | 1.32 | 0.00 | 5.35 | 0.01 | 10.27 | 0.03 |

**Table:** Percent of partitions ending in conflicting finalization, by the weaker side's share and duration.

For partitions that outlast the lock-in, the share that matters under the CHIP's rule is about one third; the 8/17 share plays no visible role.

- At 60 minutes the CHIP's rule is better than today's at every share examined.
- At 120 and 240 minutes the two curves cross between a weaker share of 33.3% and 35% (interpolated: 33.5% at 120 minutes, 33.6% at 240). Above the crossing the CHIP's rule is worse, and from about 40% conflicting finalization is likely (83.62% at 120 minutes, 97.32% at 240).
- With the weaker side at 30% or less the CHIP's rule is better and rarely fails (3.04% at 120 minutes, 6.31% at 240).
- At exactly one third it fails 21% to 36% of the time over 120 to 240 minutes: the transition is steep, not a cliff.

No split heals once the partition outlasts the weaker side's own finalization, which in the model takes on average about `101 / share` minutes (202 minutes at 50%, 337 at 30%): at a 30% share and 360 minutes the CHIP's rule fails 76.02% of the time, worse than today's 53.63%. This is without ASERT relief, so later than the timeline table above: by 2 minutes at 49:51 (206 against 204) and by 96 at 10:90 (1,010 against 914).

#### Accidental vs Adversarial Partitions

Accidental partitions arise from infrastructure failures: cable cuts, BGP misconfigurations, or datacenter outages.
In non-adversarial scenarios, the partition itself slows block production on both sides: the weaker side produces blocks at a reduced rate (e.g., 200% slower if it has 33% of hashpower), and the stronger side also slows (e.g., 50% slower if it has 67% of hashpower).
This extends the time before either side reaches finalization, providing additional response time for operators to detect and address the partition.

Adversarial partitions require sustained network-level compromise (BGP hijacking, physical isolation of mining facilities) for long enough to push the weaker side past the parking lock-in and toward finalization — from roughly 75–80 minutes at an even split in the [partition model](#partition-healing-model), longer for uneven splits — against a geographically distributed network.
If they do not want to arouse suspicion (blocks slowing down on both tips), they would have to contribute additional hashpower to have one or both tips produce blocks at normal cadence.
This is extremely difficult, and miners would detect unusual network behavior well before finalization.

#### Network Partitions: Impact of Faster Blocks

**What improves:**

- Shallow-split signs surface ~10x sooner: a 3-deep divergence appears in roughly 3 minutes instead of 30 at target cadence, though the slowdown from hashpower being split across both tips stretches this in practice.
- The tenfold-finer block cadence yields ten times more hashrate samples per competing tip in any fixed window, so the two tips' block-production rates diverge measurably sooner and the side with majority support is identified with greater statistical certainty.
- Partitions that end well before the weaker side reaches the lock-in heal more often than today at every split (in the model, every split at 40 and 60 minutes).
- Partitions past the lock-in heal more often than today when the weaker side holds 30% of the hashpower or less (in the model, at every duration examined up to 240 minutes).

**What gets worse:**

- Partitions past the lock-in with the weaker side above about one third heal less often than today: at an even split from 75 minutes, at 60/40 from 95 minutes (see [Partition Healing Model](#partition-healing-model)).

**What remains unchanged:**

- Parking and finalization wall-clock thresholds (~40 minutes to the 2x lock-in, ~120 minutes to finalization, ~80-minute response window), since both are chainwork-scaled on an unpartitioned chain; a split stretches the window, see [Interaction with Parking and Finalization](#interaction-with-parking-and-finalization).
- The one-third share below which a partition past the lock-in resolves automatically in expectation.
- Manual intervention for partitions past the lock-in whose weaker side holds more than about a third of the hashpower, and for any partition that outlasts finalization.

**What requires attention:**

- Monitoring systems must distinguish between normal orphan races (slightly more frequent with faster blocks) and partition-induced divergences.
- Alerting thresholds may need adjustment since shallow reorgs become more common.

The response procedures and the wall-clock milestones are unchanged, and the finer cadence makes a forming partition easier to detect and diagnose.
Short partitions, and longer ones whose weaker side holds 30% of the hashpower or less, heal more often than today; long partitions with the weaker side above about one third heal less often.

### Hashrate Volatility and Recovery

Bitcoin Cash experiences hashrate volatility from two sources: shifting relative profitability between SHA256d chains, and market-wide downturns that reduce mining profitability across the industry.
ASERT handles these fluctuations identically regardless of target block time: difficulty adjusts based on timestamp deviation in seconds, not block count.
A sustained 2x hashrate (+100%) reaches +50% difficulty after 2 days, and a sustained 0.5x hashrate (-50%) reaches -25% difficulty after 2 days.

However, faster blocks improve network behavior in three ways: reduced DAA volatility from natural variance, more graceful degradation during hashrate drops, and easier recovery afterward.

#### Reduced DAA Volatility

Block production is a Poisson process with high variance.
Individual block times vary widely around the target: some blocks arrive in seconds, others take several multiples of the target time.
With 10-minute blocks, a single lucky 2-minute block or unlucky 50-minute block creates a significant timestamp deviation that ASERT incorporates into the next difficulty calculation, resulting in +0.19% or -0.96% adjustment.
With 1-minute blocks, a single lucky 12-second block or unlucky 5-minute block results only in +0.02% or -0.1% adjustment.

With 1-minute blocks, the same wall-clock period contains 10x more samples.
While individual blocks still vary, their smaller deviations per block partially cancel out over the same time interval.
The Law of Large Numbers applies: more frequent sampling reduces the impact of outliers on cumulative timestamp deviation.

Consider a 1-hour window:

- With 10-minute target: ~6 blocks, higher relative variance in cumulative deviation
- With 1-minute target: ~60 blocks, relative standard deviation reduced by factor of ~&radic;10

This smoothing effect reduces unnecessary difficulty oscillations caused by natural variance rather than actual hashrate changes.
The DAA responds to genuine hashrate shifts with the same speed (same half-decay time in seconds), but with less noise from random block time fluctuations.

#### Degraded Operation

When hashrate drops significantly, blocks slow proportionally, though ASERT's continuous adjustment partially compensates.
At 10% of normal hashrate:

- With 10-minute target: blocks initially arrive every ~100 minutes, gradually improving as difficulty falls
- With 1-minute target: blocks initially arrive every ~10 minutes, gradually improving as difficulty falls

The 1-minute target network remains usable during a crisis, producing blocks at what was previously considered normal cadence.
Users experience delays, but the network continues processing transactions and accumulating chainwork.
With a 10-minute target, the same hashrate drop renders the network nearly unusable for casual transactions.

#### Recovery from Low Hashrate

When hashrate drops and blocks slow down, ASERT continuously reduces difficulty to compensate.
Recovery is easier on the miners with 1-minute blocks, as the lower absolute difficulty means fewer hashes are needed to produce the blocks that bring the network back to normal cadence.

Each recovery block with a 1-minute target requires 1/10th the chainwork of a recovery block with a 10-minute target.
This lowers the amount of hashes needed to mine a block, update ASERT with a new timestamp, and continue the feedback loop toward normal operation.

#### Security Implications

These resilience improvements do not create new attack vectors:

- Chainwork requirements for rewriting history remain unchanged; lower per-block difficulty means proportionally lower per-block chainwork contribution.
- Reduced DAA volatility affects honest miners and attackers equally; no party gains a relative advantage.
- An attacker gains nothing from reduced hashrate scenarios; honest miners benefit from easier recovery just as much.

The benefit is purely for network liveness and stability.
A network that responds more smoothly to hashrate changes and can survive extreme volatility is more robust than one subject to larger difficulty swings or one that becomes unusable under the same conditions.

### Recommendation for Exchanges

Auto-finalization fires on `max(depth, age)`, so a block is not finalized the instant it reaches the 6,000-tick depth gate. What finalizes is the deposit's own block — the one buried under the stack, not the tip: it finalizes at the first block connection that leaves it at least 100 blocks deep and occurs two hours or more after the deposit's block was received. The check runs only when a block connects, never on a timer. At target cadence it is the second gate that decides, and when it opens varies, because the number of blocks mined in two hours is Poisson with mean 120 on a 1-minute chain and 12 on a 10-minute chain. The deposit's block is therefore final at 101 confirmations 2.8% of the time and at 121 confirmations 49% of the time; on today's chain, 24% at 11 and 46% at 13. A confirmation count cannot stand in for the aging gate, and 121 is not "finalized" — it is where finality becomes even odds.

That splits the guidance in two, because reversibility and finality are bounded by different quantities.

**Reversibility is bounded by hashpower.** Past the 2,400-tick lock-in, parking asks a competing chain for double the defending work. At `k` confirmations the honest chain is `k` blocks deep from the fork, the deposit's block included, so the competing chain needs more than `2k` blocks, that is `2k + 1`. An attacker holding a fraction `q` of the hashpower — a ratio `r = q/(1 - q)` against the rest of the network — expects `rk` blocks in the time the network finds `k`. Those are equal at `r = (2k + 1)/k`: 2.008 at 121 confirmations, tending to 2. The boundary therefore sits at two thirds of the network however long the recipient waits, and no count moves it.

Pricing the attacker at a multiple of the honest network's hashpower, the fewest confirmations whose break-even prize passes one million BCH are:

| Attacker vs honest | `q` | Today | CHIP |
|---|---|---|---|
| 0.5× | 1/3 | 11 (110 min) | 40 (40 min) |
| 1× | 1/2 | 18 (180 min) | 78 (78 min) |
| 1.5× | 3/5 | 23 (230 min) | 125 (125 min) |
| 2× | 2/3 | 26 (260 min) | 156 (156 min) |

One million BCH is 1.75x the richest BCH address's balance ([572k](https://bitinfocharts.com/top-100-richest-bitcoin%20cash-addresses.html) as of time of this writing), so it stands in for "no attainable prize" rather than a market estimate. The prize is the attacker's aggregate, not one deposit: one secret chain reverses the deposits at every venue it was sent to (see the note on simultaneous targets in [Double-Spend Break-Even](#double-spend-break-even)). The counts come from the double-spend race of [Security Against Double-Spend Attack](#security-against-double-spend-attack), with finalization's aging gate on the real clock; `extras/races/double_spend.py --policy` reproduces them.

The 1-minute chain reaches each level in between a third and two thirds of the wall-clock time: 110 → 40 minutes at 0.5×, 260 → 156 at 2×. The lock-in is at 40 minutes on both chains; the difference is that double work there means a lead of 41 one-minute blocks rather than 5 ten-minute ones, which luck rarely delivers, so the requirement is a wall rather than a race that has to be re-won every ten minutes.

The two chains trade resistance against finality in opposite directions, and the gap closes as the attacker strengthens. Today's answers all land at or past the 100-minute depth gate, so 18–26 confirmations is near final as well as resistant: 90% to 99.9%. The 1-minute chain's answers for 0.5× and 1× sit well below the 6,000-tick gate, so 40 and 78 confirmations resist a 0.5× and a 1× attacker while the block is not final at all. A service pricing a 1× attacker and needing only economic resistance can release at about 80 minutes and ignore finalization; one that also wants the block to be final, rather than merely expensive to reverse, needs about 150 confirmations, which is the third policy below.

At 1.5× the criteria come close: 125 confirmations, 63% final. At 2× they meet, and the meeting is structural rather than coincidental. At two thirds the attacker's expected lead exactly matches the requirement, so the race has no drift in either direction and only the room left before the gate decides it — which is why the count for economic resistance is also the count at which the block is essentially final.

**Above two thirds, the count helps only where it outlasts the aging gate.** The requirement is met almost immediately at release depth, so the attacker's odds collapse to one minus the chance the block is already final: at 121 confirmations and three times the honest hashpower, the 51% success probability is entirely the half of the time the gate has not closed. Past that depth the count stops being a barrier and becomes a clock, and it is only as good as the gate it races against.

**Bailing out is what keeps those odds cheap, and it is a one-shot.** The break-even ratios in the tables above assume the attacker may abandon at any point without cost — the accounting in which publishing a chain that clears parking is free. He need not lose money on a failed attempt: he can publish the secret chain and claim its block rewards, provided it out-works the honest chain by the required margin. Against a 100-confirmation policy that is 201 blocks at two thirds of the hashpower. But publishing it *is* a 100-block reorg, visible to the whole network, so the first bail-out converts a covert attempt into an overt one and in practice ends the campaign: deposits get suspended. Staying silent instead forfeits the 201 blocks of rewards. Under a 150-confirmation policy the bail-out is near-certain on the first attempt — about 99% of the time, since success at that depth and three times the honest hashpower is under 1% — so the ratio is a per-attempt number for a manoeuvre available roughly once.

**Accelerating the honest chain costs him far more.** A 150-confirmation policy is not merely a longer wait: at normal cadence it is largely protected by finality, because 150 one-minute confirmations arrive after the 120-minute aging gate about 99.4% of the time, so the recipient's release lands after the deposit's block is already final and no reorg is possible. To attack it the attacker must compress 150 confirmations into the 120 minutes before the gate closes, which means lending the honest network 25% of its own hashpower to raise its cadence to 1.25 blocks per minute. At the release the honest chain then holds 150 blocks, so parking asks for more than 300 on the secret side — 2.5 blocks per minute, or 2.5× the honest network's hashpower on his own chain, plus the 0.25× he is lending, for 2.75× in total. His required share is still two thirds, but of a network now 3.75× its original size, so the defence is not a different threshold; it is a much larger absolute bill. (The arithmetic holds difficulty fixed; over 120 minutes a network 3.75× its usual size would drift difficulty by a few percent, which does not change the conclusion.) The same manoeuvre exists against today's 15 confirmations (lend 0.25×, then out-work 15 ten-minute blocks two to one inside the two hours: the same 2.75×), so the multiple is not what separates the two chains. What separates them is how often the attacker can do without it: a release at 15 confirmations today comes before finality 32% of the time, and then he needs nothing beyond the race itself, which by the table above pays on a million BCH from about 0.8× the honest network; at 150 one-minute confirmations it comes before finality 0.6% of the time.

Either ending costs him rewards, which makes 2.75× a floor rather than the real price. Publishing the secret tip orphans the blocks his loaned hashpower mined on the honest chain; abandoning silently forfeits the 300-odd blocks on the secret chain, the more expensive of the two. The 0.25× therefore buys work that never returns.

**Where counting stops.** Above two thirds the count is a clock, and the only remaining barrier is whether the deposit's block is already final. That is a node-local answer rather than a count of blocks: a node that has finalized one block refuses any chain that does not contain it, so two nodes that finalized conflicting blocks at the same height each keep reporting their own side. A confirmation count cannot express it, and this specification does not attempt to. Three count-based policies cover the range this document analyses; computing or corroborating a finalized-block answer is a separate layer, named below as a category and left to services.

**Conclusion.** Three policies cover the range this document specifies, and the text stops there. Each is a count of blocks or ticks evaluated on the node's own view; none reads a finalized-block answer.

1. **Fastest, least final.** `confirmations >= 15 && confirmations_ticks >= 4800` is `max(15 blocks, 4,800 ticks)`: inert on today's chain, where 15 confirmations already carry 9,000 ticks, and 80 one-minute confirmations after activation. That resists an attacker of about 1× the honest network's hashpower, against today's ~0.8×, and arrives in 80 minutes rather than 150. It sits below the aging gate, so it carries no finality — 0% against the 68% that 15 confirmations happen to have today.

2. **Today's security, 23 minutes sooner.** 127 one-minute confirmations is the first count at which the 1-minute chain reaches the 68% finality of today's 15 confirmations (70%, against 66% at 126), and it resists about 1.5× the honest network against today's ~0.8×. It is no worse than the status quo on any axis: at least the same finality, a stronger attacker resisted, less wall-clock time. Nothing else changes and the node already exposes `confirmations_ticks`.

3. **Strictly more secure than today.** 15 confirmations re-expressed as 9,000 ticks becomes 150 one-minute confirmations: the same 150 minutes, but resisting about 1.9× the honest network, roughly 2.4 times today's. At normal cadence the release lands after the aging gate about 99.4% of the time, when the block is already final; only in the other 0.6% can the attacker do without compressing the honest chain into the 120 minutes, at 2.75×.

| Policy | conf (10-min → 1-min) | release | finality | attacker resisted |
|---|---|---|---|---|
| `15 && 4,800 ticks` | 15 → 80 | 150 → 80 min | 68% → 0% | 0.8× → 1.0× |
| today's finality | 15 → 127 | 150 → 127 min | 68% → 70% | 0.8× → 1.5× |
| `9,000 ticks` | 15 → 150 | 150 → 150 min | 68% → 99.4% | 0.8× → 1.9× |

Each policy as it would apply on today's chain and on the 1-minute chain. "Attacker resisted" is the largest multiple of the honest network's hashpower against which no prize up to one million BCH pays, the measure of the table above (`double_spend.py --policy` gives the counts; the multiples are 0.79, 1.01, 1.54 and 1.90). It is not the 2.75× of the previous paragraphs, which is what forcing a release before finality costs an attacker who must also speed up the honest chain.

**Beyond counting.** Two further policy shapes exist, and this document does not specify either. One releases on the finalized-block answer of a single trusted node; the other requires several independently operated nodes to agree before crediting. They differ from the three above in kind rather than degree, and they are outside the scope of this specification, because the questions they turn on are not settled here:

- what evidence establishes that an observer is seeing the network rather than a partition;
- how finalized histories reported by different observers are compared against each other and against the deposit's block;
- what a failed or unavailable read means relative to a successful read that returns an empty hash;
- how an observer that has already finalized past an older fork can be covered at all.

Two properties of the node make those questions unavoidable for anyone who takes the categories up. Finality state is held in memory only, so it clears on restart and coverage must be re-established. And the absence of a competing tip in `getchaintips` proves neither full network visibility nor the absence of a dispute — even diverse peer connections cannot prove sight of every branch — so a procedure that infers agreement from silence is unsound. A service exposed to a supermajority-scale attacker, or to a finalization split between nodes, should expect to design and analyse that layer for itself; the specification does not tell it how.

Censorship of the deposit itself is a separate question, upstream of finalization: a transaction that sits unmined while the chain produces blocks at cadence and peers report it is being excluded, which delays reaching any of these policies but does not affect what to do once a block contains it.
