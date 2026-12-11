%% Initialization and File Paths
clear;
close all;
clc;

root = fileparts(mfilename('fullpath'));
data = fullfile(root, '..', '04_Experimental_Data');
out = fullfile(root, 'MATLAB_Output');

if ~isfolder(out)
    mkdir(out);
end

%% Component Values and Frequency Range
C = readtable(fullfile(data, 'components.csv'), ...
    'VariableNamingRule', 'preserve');

R = containers.Map(cellstr(string(C{:, 2})), C{:, 3});
v = @(name) R(name);

f = logspace(1, 5, 801).';
s = 1j * 2 * pi * f;

%% Theoretical Transfer Functions
% Bass low-pass filter
K1 = 1 + v('RLPF') / v('RLPG');
a1 = v('CLP2') * (v('RLP1') + v('RLP2')) ...
    + (1 - K1) * v('RLP1') * v('CLP1');
a2 = v('RLP1') * v('RLP2') * v('CLP1') * v('CLP2');

% Midrange band-pass filter
K2 = 1 + v('RBPF') / v('RBPG');
t1 = v('RBP1') * v('CBP1');
t2 = v('RBP2') * v('CBP2');

% Treble high-pass filter
K3 = 1 + v('RHPF') / v('RHPG');
b1 = v('RHP1') * (v('CHP1') + v('CHP2')) ...
    + (1 - K3) * v('RHP2') * v('CHP2');
b2 = v('RHP1') * v('RHP2') * v('CHP1') * v('CHP2');

% Audio input conditioning
rm = 1 / (1 / v('RMIXL') + 1 / v('RMIXR'));
ti = (rm + v('RIN')) * v('CIN');

% Combined frequency responses
H = [ ...
    K1 ./ (1 + a1 * s + a2 * s.^2), ...
    K2 * t1 * s ./ ((1 + t1 * s) .* (1 + t2 * s)), ...
    K3 * b2 * s.^2 ./ (1 + b1 * s + b2 * s.^2), ...
    v('RIN') / (rm + v('RIN')) * ti * s ./ (1 + ti * s) ...
];

%% Linear Model and Experimental Data
Z = readmatrix(fullfile(root, 'linear_model_ac.csv'));
assert(max(abs(Z(:, 1) - f)) < 1e-6);

S = Z(:, 2:2:end) + 1j * Z(:, 3:2:end);

names = {'Bass', 'Mid', 'Treble', 'Audio'};
files = {'bass_final', 'mid_final', 'treble_final', 'audio_final'};

colors = [ ...
    .70 .19 .24; ...
    .14 .50 .35; ...
    .16 .35 .63; ...
    .48 .36 .62 ...
];

for k = 1:4
    T = readtable(fullfile(data, [files{k} '.csv']), ...
        'VariableNamingRule', 'preserve');
    meas{k} = T{:, 1:3}; %#ok<SAGROW>
end

%% Filter Magnitude Response
figure('Color', 'w');
hold on;

for k = 1:3
    semilogx(f, 20 * log10(abs(H(:, k))), ...
        'Color', colors(k, :), ...
        'LineWidth', 1.5, ...
        'DisplayName', [names{k} ' ideal']);

    semilogx(f, 20 * log10(abs(S(:, k))), '--', ...
        'Color', colors(k, :), ...
        'HandleVisibility', 'off');

    a = meas{k};
    semilogx(a(:, 1), 20 * log10(a(:, 3) ./ a(:, 2)), 'o', ...
        'Color', colors(k, :), ...
        'MarkerFaceColor', 'w', ...
        'HandleVisibility', 'off');
end

set(gca, 'XScale', 'log');
xlim([20 20000]);
ylim([-65 8]);
grid on;
xlabel('Frequency (Hz)');
ylabel('Gain (dB)');
title('Solid: ideal; dashed: linear model; markers: measured');
legend('Location', 'south');
saveplot(gcf, out, 'filter_magnitude');

%% Filter Phase Response
figure('Color', 'w');
hold on;

phase = readtable(fullfile(data, 'phase.csv'), ...
    'VariableNamingRule', 'preserve');

for k = 1:3
    semilogx(f, angle(H(:, k)) * 180 / pi, ...
        'Color', colors(k, :), ...
        'DisplayName', names{k});

    semilogx(f, angle(S(:, k)) * 180 / pi, '--', ...
        'Color', colors(k, :), ...
        'HandleVisibility', 'off');

    q = strcmp(string(phase{:, 1}), names{k});
    semilogx(phase{q, 2}, phase{q, 4}, 'o', ...
        'Color', colors(k, :), ...
        'HandleVisibility', 'off');
end

set(gca, 'XScale', 'log');
xlim([20 20000]);
ylim([-195 195]);
grid on;
xlabel('Frequency (Hz)');
ylabel('Phase (deg)');
title('Measured phase sign inferred; not independently verified');
legend('Location', 'best');
saveplot(gcf, out, 'filter_phase');

%% Audio Conditioning Response
figure('Color', 'w');
semilogx(f, 20 * log10(abs(H(:, 4))), ...
    f, 20 * log10(abs(S(:, 4))), '--');
hold on;

a = meas{4};
semilogx(a(:, 1), 20 * log10(a(:, 3) ./ a(:, 2)), 'o');

grid on;
xlim([20 20000]);
ylim([-.8 0]);
xlabel('Frequency (Hz)');
ylabel('Gain (dB)');
legend('Ideal', 'Linear model', 'Measured');
saveplot(gcf, out, 'audio_conditioning');

%% Theoretical Filter Metrics
w1 = 1 / sqrt(a2);
Q1 = sqrt(a2) / a1;
w3 = 1 / sqrt(b2);
Q3 = sqrt(b2) / b1;

z1 = 2 - 1 / Q1^2;
z3 = 1 / Q3^2 - 2;

fc1 = w1 / (2 * pi) * sqrt((z1 + sqrt(z1^2 + 4)) / 2);
fc3 = w3 / (2 * pi) * sqrt((z3 + sqrt(z3^2 + 4)) / 2);

fH = 1 / (2 * pi * t1);
fL = 1 / (2 * pi * t2);
BW = fH + fL;
f0 = sqrt(fH * fL);

flo = (sqrt(BW^2 + 4 * f0^2) - BW) / 2;
fhi = flo + BW;

%% Experimental Filter Metrics
g1 = meas{1}(:, 3) ./ meas{1}(:, 2);
g2 = meas{2}(:, 3) ./ meas{2}(:, 2);
g3 = meas{3}(:, 3) ./ meas{3}(:, 2);

p1 = mean(g1(1:3));
p2 = max(g2);
p3 = mean(g3(meas{3}(:, 1) >= 5000));

cut1 = crossAt(meas{1}(:, 1), g1, p1 / sqrt(2), 300, 350);
cut2a = crossAt(meas{2}(:, 1), g2, p2 / sqrt(2), 240, 250);
cut2b = crossAt(meas{2}(:, 1), g2, p2 / sqrt(2), 1750, 1800);
cut3 = crossAt(meas{3}(:, 1), g3, p3 / sqrt(2), 1600, 1625);

%% Theory and Experiment Comparison
metrics = table( ...
    ["Bass cutoff"; ...
     "Mid lower cutoff"; ...
     "Mid upper cutoff"; ...
     "Treble cutoff"; ...
     "Mid bandwidth"; ...
     "Mid geometric centre"; ...
     "Bass gain"; ...
     "Mid peak gain"; ...
     "Treble gain"], ...
    [fc1; flo; fhi; fc3; BW; f0; K1; K2 * fL / BW; K3], ...
    [cut1; cut2a; cut2b; cut3; cut2b - cut2a; ...
     sqrt(cut2a * cut2b); p1; p2; p3], ...
    'VariableNames', {'Metric', 'Theory', 'Experiment'});

disp(metrics);
writetable(metrics, fullfile(out, 'metrics.csv'));

%% Linearity Analysis
L = readtable(fullfile(data, 'linearity.csv'), ...
    'VariableNamingRule', 'preserve');

figure('Color', 'w');
hold on;
fitResults = zeros(3, 4);

for k = 1:3
    q = strcmp(string(L{:, 1}), names{k});
    x = L{q, 4};
    y = L{q, 5};

    p = polyfit(x, y, 1);
    yfit = polyval(p, x);

    fitResults(k, :) = [ ...
        p, ...
        1 - sum((y - yfit).^2) / sum((y - mean(y)).^2), ...
        max(abs(y - yfit)) ...
    ];

    plot(x, yfit, ...
        'Color', colors(k, :), ...
        'HandleVisibility', 'off');

    plot(x, y, 'o', ...
        'Color', colors(k, :), ...
        'DisplayName', names{k});
end

xlabel('Input (mVpp)');
ylabel('Output (mVpp)');
grid on;
legend('Location', 'northwest');
saveplot(gcf, out, 'linearity');

writetable(array2table(fitResults, ...
    'VariableNames', {'Slope', 'Intercept_mV', 'R_squared', 'MaxResidual_mV'}, ...
    'RowNames', names(1:3)), ...
    fullfile(out, 'regression.csv'), ...
    'WriteRowNames', true);

%% ADC Frequency Discrimination
A = readtable(fullfile(data, 'integrated_adc_rms.csv'), ...
    'VariableNamingRule', 'preserve');

base = mean(A{strcmp(string(A{:, 1}), 'baseline'), 5:7}, 1, 'omitnan');
tones = [100 630 5000];
raw = zeros(3, 3);
clean = raw;

for k = 1:3
    q = strcmp(string(A{:, 1}), 'higher volume') & A{:, 3} == tones(k);
    raw(k, :) = mean(A{q, 5:7}, 1, 'omitnan');
    clean(k, :) = sqrt(max(0, raw(k, :).^2 - base.^2));
end

figure('Color', 'w');
h = bar(categorical(string(tones), string(tones), 'Ordinal', true), clean);

for k = 1:3
    h(k).FaceColor = colors(k, :);
end

xlabel('Input (Hz)');
ylabel('Estimated RMS (ADC counts)');
legend(names(1:3));
grid on;
saveplot(gcf, out, 'adc_discrimination');

%% ADC Noise Analysis
cond = {'DMA off', 'DMA animated, no AUX', 'DMA black, no AUX'};
N = zeros(3, 3);

for k = 1:3
    N(k, :) = mean(A{strcmp(string(A{:, 2}), cond{k}), 5:7}, 1);
end

figure('Color', 'w');
h = bar(N);

for k = 1:3
    h(k).FaceColor = colors(k, :);
end

xticks(1:3);
xticklabels({'DMA off', 'Animated', 'Black / DMA on'});
ylabel('Idle RMS (counts)');
legend(names(1:3));
grid on;
saveplot(gcf, out, 'adc_noise');

%% ADC Results Export
T = table(tones.', ...
    raw(:, 1), raw(:, 2), raw(:, 3), ...
    clean(:, 1), clean(:, 2), clean(:, 3), ...
    'VariableNames', {'Hz', 'Bass_raw', 'Mid_raw', 'Treble_raw', ...
                      'Bass_est', 'Mid_est', 'Treble_est'});

disp(T);
writetable(T, fullfile(out, 'adc_summary.csv'));

%% Optional LTspice AC Response
if isfile(fullfile(root, 'ltspice_ac.csv'))
    Z = readmatrix(fullfile(root, 'ltspice_ac.csv'));

    figure('Color', 'w');
    hold on;

    for k = 1:3
        semilogx(Z(:, 1), ...
            20 * log10(abs(Z(:, 2 * k) + 1j * Z(:, 2 * k + 1))), ...
            'Color', colors(k, :));
    end

    set(gca, 'XScale', 'log');
    grid on;
    xlabel('Frequency (Hz)');
    ylabel('Gain (dB)');
    legend(names(1:3));
    saveplot(gcf, out, 'ltspice_export');
end

%% Local Functions
function v = crossAt(f, g, target, a, b)
    i = find(f == a, 1);
    j = find(f == b, 1);
    v = f(i) + (target - g(i)) * (f(j) - f(i)) / (g(j) - g(i));
end

function saveplot(fig, out, name)
    exportgraphics(fig, fullfile(out, [name '.png']), 'Resolution', 300);
    exportgraphics(fig, fullfile(out, [name '.pdf']), 'ContentType', 'vector');
end
